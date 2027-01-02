#### 2027-01-02 *0.1.110*
- **The Forward window shows who each chat is.** Every chat in its list has
  its picture beside the box - the profile or group picture, else the
  initials in the person's colour or the group's mark, as in the chat list.
  So two chats of one name are told apart.
- **The picture being forwarded is shown before it is sent**, small, beside
  its words in the *Forwarding* box - as the bar over the message field shows
  the picture replied to.

#### 2027-01-02 *0.1.109*
- **Copy in the bar over a message copies it at once.** It started the
  choosing of several messages, so one message took a second click. Several are
  chosen from the message's menu alone: right click, *Copy text*, then a click
  on each of the others. The switch for the bar's Copy in *Settings > Handling >
  Copy messages* is gone; the one for the menu stays.

#### 2027-01-02 *0.1.108*
- **Your spelling is checked while you write, and corrected if you like.**
  A misspelled word in the message field is underlined; a right click on it, or
  F7, offers what was meant. Two controls are new at the right end of the
  status line:
  - *Auto-correct* corrects a word as soon as it is typed. It is off until you
    tick it; Ctrl+Z takes a correction back.
  - Beside it stands the language. *Auto: Deutsch (Germany)* is the one ChatCube found you
    writing in, and it changes by itself after about four words in another. A
    click opens the list to choose one that stays, or *Detect Language
    Automatically* again. *Check spelling* there switches it all off.
  - Code, addresses, @names, #tags and a command such as `/join` are left alone.
  - The languages are the dictionaries the computer has. On a phone the
    keyboard checks and corrects, as before.

#### 2027-01-02 *0.1.107*
- **A lost connection is explained in the system's language** when the cloud
  storage cannot be reached, no longer in the network library's English.

#### 2027-01-01 *0.1.106*
- **The rows of an opened list grow with the text.** The lists of the profile
  and of the main window had 28 px whatever the text size; they take the row
  height of every other application's now. The lists, menus and dialogs follow
  the person's *Corners* (UOS-Settings > Appearance > Look); the chats keep
  their own.
- **A newly linked device gets your earlier chats whole.** While a device
  copied them from another of yours, a chat could stop part of the way: the
  device had its last messages, the older ones were missing, and it said that
  everything was there. Two things did that, and both are put right:
  - The device could ask for the same part of a chat twice, when something
    else kept it busy just as the first was being saved. It took the second
    for the end of the chat.
  - *The last 30 days*, and then *Everything* before the first answer was
    there: the newest chat could be taken for complete with what it had of
    the last 30 days.

#### 2027-01-01 *0.1.105*
- **Your earlier chats are given to another of your devices only by your
  word.** A linked device could fetch all your chats from any of your other
  devices whenever it asked - also one that had come into someone else's
  hands and was not yet logged out. Now:
  - What was written since a device was linked is given to it as before: it
    was sent to that device anyway.
  - What was written before is given without a question only by your main
    device, in the first quarter of an hour after it linked that device -
    when you stood at both and compared the number.
  - Later, or when another of your devices is the one that is asked, that
    device asks you first: *Let "Laptop" copy your earlier chats?*, with how
    far back it asks. *Allow* lets it copy them, from then on without another
    question; *Don't allow* tells it no. Enter says no. The same is in
    *Settings > Networks > Devices*, under *Manage* beside the device that
    asks.
  - The device that asked says that it waits for your answer on the other
    device, and that it was not allowed when you said no.
  - A device you log out loses what it was allowed: let back in, it asks
    again.
  A ChatCube from before this version that asks is given the chats once you
  allowed it, without being able to say that it waits.

#### 2027-01-01 *0.1.104*
- **The profile picture can be any picture, drawing or 3D model**: an SVG or
  CorelDRAW logo, a PDF's first page, an STL model ... besides the photo types. It
  is drawn first and then placed in the circle as a photo is. On a phone: photos,
  SVG, PDF and STL.

#### 2027-01-01 *0.1.103*
- **The call bar fits a narrow window.** With long words (Greek, Russian) or a
  long name *Hang up* was pushed out of the window. The buttons now give up
  their words when there is no room - *Hang up*, *Accept* and *Decline* last -
  and are icons whose tooltips say them; the name is shortened. The microphone
  and camera icons show how it stands: crossed out is off.
- An ID chats once its e-mail address is confirmed (relay 1.20.0). Until the link in the e-mail was opened,
  ChatCube says so over the chats, with *Send again* and *Edit profile*, and nothing is written, called, added or
  joined on its own network; the other messengers work, and what others send arrives. It goes on by itself the
  moment the link is opened. The same holds after the address was changed, and for IDs from before that never
  confirmed theirs. A relay that cannot send e-mail asks for none; `CHATCUBE_RELAY_REQUIRE_EMAIL=0` switches it off.
- *Recover my ChatCube ID* sends its e-mail also when the ID's address was never confirmed; confirming the recovery
  confirms the address. An ID without recovery gets an e-mail that says so, with the link that confirms the
  address. An ID that did confirm the address always comes before one that did not.
- Saving the profile on a linked device no longer takes the ID's e-mail address and phone number away, and a device
  that was off while the address was changed on another one no longer puts the old address back at its next sign-in.
- A picture or file opened in the very moment the last of it arrived now opens. ChatCube had it, and waited for it for
  good, or read it empty while it was being written a second time.
- **Recovering or linking your ChatCube ID no longer takes the other
  messengers away.** *Recover my ChatCube ID* and *Link this device* took the
  whole window, and while the e-mailed link was waited for there was no way
  back to the chats. Both now open in a window of their own beside the chats,
  which stay in use, and *Cancel*, Escape or the window's x ends it at every
  step.
- **A recovery by the phone number goes on with its window closed.** It takes
  a day, so *Close and keep waiting* takes you back to your other messengers;
  the notice over them says when the ID arrives, and opens the window again.
  It goes on after a restart too, also on a computer that is none of the ID's
  devices. *Cancel the recovery* is new: until now the computer that asked
  could not change its mind, and the ID came to it a day later all the same.
- **A computer without a ChatCube ID keeps its other messengers.** When the ID
  was removed from this computer - on the main device, say - ChatCube showed
  its first page alone: Telegram, Matrix and the others were out of reach
  until there was an ID again, and did not even sign in at the next start.
  Their chats now stay, under a notice with the ways to have an ID here again.
- Somebody who accepts your request while your ChatCube is still reading its contacts is shown as online right away, and
  your messages go to them directly. Until now they could look as if nothing were known about them until they went and
  came back.
- **A phone number is confirmed only with a paid ULTRA OS Cloud plan.** The
  SMS with the code is paid for by whoever runs the relay, and until now any
  ChatCube ID could ask for five an hour - and an ID costs nothing to make:
  forty new IDs from one network address had the relay send 200 SMS to one
  number in under three seconds. That is how "SMS pumping" takes a service's
  money (the number belongs to whoever asks, and its carrier shares what the
  SMS cost). Now:
  - The relay (1.19.0) texts a code only for an ID whose owner pays for a
    plan. It knows no accounts, so the store's portal says it: a signed pass
    for one ChatCube ID, which ChatCube fetches with your ULTRA OS Cloud
    sign-in (*Settings > Networks > Cloud storage*) and shows the relay each
    time *Edit profile* opens. The pass says that the account pays and until
    when - not who you are.
  - Under the phone number, Edit profile says what is missing: sign in to
    your cloud account, or *See the plans* when it has none. A number typed
    before the plan was known gets its code as soon as it is.
  - One account stands for one ChatCube ID at a time. A plan that ends takes
    nothing away: a confirmed number stays confirmed.
  - Few SMS whatever happens: three codes a day to one number, ten in thirty
    days for one account, and a daily total for the whole relay
    (`CHATCUBE_RELAY_SMS_PER_DAY`, 200) past which it sends none and e-mails
    its operator.
  - **Updating a relay:** set `CHATCUBE_RELAY_PLAN_ISSUER` to the store's
    account address, or a relay that texted codes texts none afterwards.
    Numbers confirmed before stay confirmed.
- **Your ID back by your phone number.** If you cannot read your ID's e-mail
  address any more, *Recover my ChatCube ID* takes its confirmed phone number
  instead, and the relay texts the link. A number can come into other hands
  (a SIM swap, a number given to the next customer), so confirming that link
  does not hand the ID over at once: the relay waits a day. Meanwhile every
  device signed in to the ID asks *Stop the recovery?* and the ID's e-mail
  address gets a link that stops it. The computer that asked says when the ID
  arrives and signs in by itself then - also when ChatCube was closed in
  between. Two such links a day and five a month are texted to one number.
- The button under the recovery form reads *Send me a link*: the link comes by
  e-mail or by SMS, whichever you typed.
- **Relay 1.19.1: an ID with a paid plan can be deleted.** *Delete my ID*, in
  ChatCube and on the relay's page, failed for an ID whose phone number a paid
  plan had confirmed: the relay kept the plan and refused to delete its owner.
  The plan goes with the ID now.
- The relay can keep its data on a PostgreSQL server (relay 1.21.0): `deploy/to-postgres.sh` installs it, carries
  everything over with each row compared, and goes back to the file by itself when a step fails. Nobody has to sign in
  again. The file (SQLite) stays the default for a small network.
- The relay answers from an index wherever it read a whole table before - finding an ID by its phone number, signing
  out, deleting an ID, tidying up -, so it stays quick with millions of IDs. An update waits for a large database to be
  brought along instead of going back after 30 seconds.
- ChatCube relay: `deploy/moderate.sh`, which reads the reports, looks for the relay in the same folders as
  `deploy/update.sh` - it looked in `/opt` and `/etc`, where the live server has neither. `update.sh` changes
  nothing when it does not find the database: it installed the new version without a copy of it, and said it
  had backed it up. Its header and the relay's README name the folders it really uses.
- **Making IDs by the thousand costs something now (UltraShield).** A
  ChatCube ID is a key, and a relay made one for every request: whoever
  wanted a hundred thousand had them for the asking. The relay (1.19.0) now
  gives a network its first three IDs of an hour as before, and makes the
  next only for a computer that solves a puzzle first - computing, a third of
  a second at the start and double with each doubling of the IDs that network
  asked for, sixty an hour at most. ChatCube solves it by itself while the
  sign-in page connects; there is nothing to look at and nothing to type. It
  is a price, not proof of a person: a computer solves it, a larger one
  faster.
  - **Updating a relay:** a ChatCube from before this cannot solve the puzzle
    and says so in the relay's words. Where many people make their IDs from
    one address with older ChatCubes, set `CHATCUBE_RELAY_REGISTER_PUZZLE=off`
    until they have updated.
- The relay keeps at most 50,000 sign-in challenges waiting for their answer
  (the oldest goes), and its nginx configuration limits what nobody has to
  sign in for to two requests a second from one address.

#### 2026-12-31 *0.1.102*
- **Translate has Japanese and Chinese**, simplified and traditional: 30
  languages in all. Each is downloaded only when you ask for it, 91 to 106 MB,
  in *Settings > Handling > Translation*.
  - ChatCube tells the three apart by the characters a message is written with.
  - A long language name takes two lines there instead of being cut off.

#### 2026-12-31 *0.1.101*
- **Translate has 21 more languages.** Arabic, Catalan, Czech, Danish, Dutch,
  Finnish, Greek, Hebrew, Hindi, Hungarian, Indonesian, Italian, Korean,
  Norwegian, Polish, Romanian, Swedish, Thai, Turkish, Ukrainian and
  Vietnamese join German, English, French, Portuguese, Russian and Spanish, 27
  in all. Each is downloaded only when you ask for it, 36 to 65 MB for most and
  122 MB for Korean, in *Settings > Handling > Translation*.
  - The languages are listed by name in your own language's order.
  - ChatCube tells which of them a message is in, also from what else the same
    person wrote; *It is written in* corrects it.
- **Arabic and Hebrew messages stay inside their bubble.** A short one began to
  the right of it, outside.
- **Translate is in a message's menu from the start.** It was hidden until it was
  turned on in *Settings > Handling > Translation*, so few could find it. While it is
  off, *Translate* now opens that page, where *Translate messages* or the
  download of a language turns it on.
  Once it is on, messages already in your language have no *Translate*, as before.
- **English is in the list of languages there**, as *Loaded*: it comes with every other
  language, so there is nothing to download. The others say *Loaded* or *Not loaded*
  too.

#### 2026-12-31 *0.1.100*
- The scrollbars follow the width chosen in UOS-Settings.

#### 2026-12-31 *0.1.99*
- **Making a ChatCube ID shows the terms, and the house rules to tick one by
  one.** Two new steps after the name: the terms of service and the privacy
  declaration, to read in English or German and accept; and *Our house rules* -
  no sexual abuse of children, no violence, no racism, no drugs or weapons, no
  terrorism, no harassment, nothing intimate without consent, no fraud - each a
  card with one sentence that says what it means. Continue waits for all eight.
  The relay keeps which version was accepted, and when. Both texts are in
  *Settings > Extras > About* too. The texts are drafts (0.2): once version 1.0 is
  in a release, whoever has an ID already is asked as well.
- **Report… for ChatCube's own chats.** In a chat's menu, a message's menu, a
  request from somebody new, and beside a public group: what is wrong, a few
  words, and the text of the message - never a picture or a file. It goes to the
  people who run the relay; the person is not told.
- **Delete my ID**, in *Settings > Extras*: the ID, its name, addresses, contacts
  and everything waiting for it are deleted at the relay, and the key and the
  chats on all the owner's devices. Without the application, the relay's page
  `/delete-id` does it by a link sent to the ID's e-mail address.
- **Relay 1.18.0**: takes reports and e-mails the operator that one came in
  (`CHATCUBE_RELAY_REPORTS_TO`); `deploy/moderate.sh` lists and decides them, and
  blocks an ID or closes a group with a reason its owner is told
  (`CHATCUBE_RELAY_SUPPORT_ADDRESS` is where to object); deletes an ID; keeps the
  terms accepted. ChatCube needs it for all of these - with an older relay the
  menus have no *Report…*, and *Delete my ID* says that the relay cannot do it.
- **Terms of service and a privacy declaration, in English and German, as drafts
  for legal review.** `Docs/Legal/Terms/ChatCube.md` and
  `Docs/Legal/Privacy/ChatCube.md`, each with a `.de.md` beside it. They cover the
  application and the relay ULTRA OS runs. The free storage and the paid storage
  plans have a section without prices: it links to the store, and
  `storage-plans.js` fills the published page with the plans the store sells at that
  moment. `Docs/Legal/Terms/README.md` lists the open questions and what the
  program needs before the terms can take effect.

#### 2026-12-30 *0.1.98*
- **A headset unplugged during a call is said at once.** The sound just
  stopped, and nothing in ChatCube told that nobody heard you any more. Two to
  three seconds after a microphone or speaker went silent a red strip under
  the call bar says so - *No microphone: you are not heard* - with *Look for
  devices again* beside it, which opens the headset again once it is plugged
  in, or the system's own devices. The strip goes when the sound is back. A
  microphone or speaker that would not open at the start of a call is said
  there too, where a long name no longer cuts it off. While another window is
  in front, ChatCube's button in the taskbar asks for attention.

#### 2026-12-30 *0.1.97*
- **Another edition of ChatCube can add to the + menu and to a message's
  menu.** `ChatCubeExtension.h`: a feature in a source file of its own adds
  the entries. ChatCube itself has none and is unchanged.

#### 2026-12-30 *0.1.96*
- **Two people who add each other at the same moment can write to each other**: one of
  them could be left with the other as a request that was never answered - "Accept the
  request before you write" - or could send text but no files until the next start.
- **ChatCube closes safely while a message is coming in**: over a direct connection the
  message could still be worked on when everything it needs was gone already, which could
  crash the program.

#### 2026-12-29 *0.1.95*
- **A call finds the device you chose when its ID changed.** The system can
  give a microphone, speaker or camera another ID - plugged into another
  socket, or after a restart. Settings found it again by its name, but only
  when its *Devices* page was opened; until then calls and the ring used the
  system's default instead. Calls, the ring and the other sounds, and the
  *Test* page now look for it by its name themselves.
- **A device that will not open during a call is said.** Choosing another
  microphone, speaker or camera during a call could end in silence without a
  word. The *Devices* page and the status line now say which device could not
  be opened, and whether the call uses the system's choice or goes on with
  the one before; the call bar's *No microphone: you are not heard* comes and
  goes with it.
- **A call that began without a microphone can be given one.** When no
  microphone, speaker or camera opened at the start of a call, choosing a
  working one in Settings did nothing until the next call. It is used at once
  now, and *Look for devices again* tries once more what is missing - also a
  headset that was unplugged during the call and is back.

#### 2026-12-29 *0.1.94*
- **The search over the chats and the one in the Forward window ignore capitals in
  every script, and accents may be left out**: "über" found no "Übersetzer"; now
  "uber" does too.

#### 2026-12-29 *0.1.93*
- **Four places where ChatCube's threads could get in each other's way are
  closed.** Nobody reported a crash from any of them; they were found with a
  checker, and each was a fault that could have shown up, rarely.
  - Signing in wrote your ChatCube ID's key while the thread that delivers
    messages was looking at it.
  - Leaving the local network, when you sign out or close ChatCube, could
    finish just before a connection's thread had said its last word.
  - Changing your name in the profile, while a message was being written or
    shown with it.
  - Signing out just as the connection to the relay was starting.

#### 2026-12-29 *0.1.92*
- **Fixed: a chat you were reading jumped to its newest message while your
  earlier chats were being copied to this device.** A linked device that
  copies your chats from another of your devices gets them a page at a time,
  and with every page the chat that was open was shown anew from its end:
  whoever had scrolled up lost their place, and the earlier messages they
  had scrolled to were gone from the list. The chat now stays where you are
  reading - at its end if you were there - and what was copied is above it
  when you scroll up, also when you had reached its first message before
  more of it came. The same holds for what a device that was away for long
  fetches from your other devices.
- **Fixed (Greek): "Could not fetch the video: ..." read wrongly.** The
  sentence put "the video" or "the file" in the genitive after an article of
  its own; it now reads like the other lines about a file that could not be
  fetched.

#### 2026-12-29 *0.1.91*
- **Calls: choose the microphone, the speaker and the camera.** Settings has
  a new section, *Calls and sounds*. Its *Devices* page lists the
  microphones, speakers and cameras the computer has and lets you choose the
  one a call uses - with a fourth choice for where the ring and ChatCube's
  other sounds play, so a call can run in the headset while the ring comes
  from the loudspeakers. *The system's choice* follows the computer, as
  before. A change applies at once, in a call that is going on too. A device
  that is unplugged stays chosen: the system's own is used until it is back.
  (Until now every call used the system's default devices, whatever else was
  connected: the framework's sound layer opened no other - see the framework
  changelog.)
- **Try the devices before a call.** The *Test* page records five seconds
  from the microphone and plays them back on the speaker, with a bar that
  shows how loud the microphone is while you speak; it says when the
  microphone heard nothing, and when a device will not open. *Test the
  speaker* plays the ring on the speaker chosen for calls, and *Show the
  camera's picture* shows what the camera sees.
- **A call rings.** Someone calling now rings, again and again until you
  answer or decline or they give up, and when you call someone you hear the
  calling tone until they answer. A call that ended, a message that came
  and a message you sent have their sound too. The *Sounds* page sets each
  of the five: ChatCube's own sound, no sound, or a sound file of yours
  (*Play* lets you hear it). The sounds are ChatCube's own, made by the
  program; a file of yours that cannot be played gives way to them, so a
  ring is never silent because a file was moved. *Play a sound* under
  Messages > New messages is the same setting as the Sounds page's *A
  message came*.
- **A call comes to the front.** When someone calls, ChatCube's window
  comes out of the taskbar and in front of the other windows, and - while
  ChatCube was not in front - a notification on the desktop says who is
  calling, with *Accept* and *Decline* on it. Where the system lets no
  window come forward by itself, the taskbar button flashes instead. Both
  can be turned off on the *Incoming calls* page. A call you missed leaves a
  notification, as a message does. On a phone ChatCube rings and shows the
  call while it is open; ringing while it is closed or in the background
  needs push notifications, which ChatCube does not have yet
  (`Apps/ChatCube/android/README.md`, `Apps/ChatCube/ios/README.md`).
- **The Mac App Store bundle answers App Store Connect's export questions.**
  Its Info.plist has `ITSAppUsesNonExemptEncryption` set to `true`: ChatCube
  encrypts with standard algorithms of its own (TLS, its end-to-end
  encryption, Matrix's Olm and Megolm, Telegram's MTProto). This is a
  declaration only; ChatCube keeps its encryption. Once App Store Connect
  has approved the encryption documents (the French declaration, where
  ChatCube is sold in France), the `ITSEncryptionExportComplianceCode` it
  issues goes into the bundle as well, and builds are no longer asked. See
  `Apps/ChatCube/macos/README.md`, *Export compliance*.

#### 2026-12-29 *0.1.90*
- **Up in the empty message field edits your last message.** It is scrolled into
  sight and its words are in the field, as after *Edit* in its menu: Enter keeps
  the change, Escape gives it up. With something written, Up moves the caret as
  before.
- **A message can be edited while it is still being sent.** *Edit* was greyed out
  until the messenger had the message - minutes, with a large picture or file.
  It now works from the moment the message shows: the new words go along with
  the file when the messenger has not taken the old ones yet, and follow as an
  edit when it has. In every messenger but IRC, which has no editing.
- **The caption of a picture or a video can be edited**, and taken away, before
  and after it was sent (XMPP: until it was sent; Signal: while the file is on
  this computer). A file sent with words from another program can have those
  changed too.
- **A change the messenger refuses is taken back.** The bubble shows the words
  the others have again, and the status line says why; until now it went on
  showing words nobody had received.

#### 2026-12-28 *0.1.89*
- **Fixed: a computer that was told to use *Recover my ChatCube ID* had no
  such button.** When your ChatCube ID is on two computers and the other one
  is its main device, this one cannot sign in: it showed your chats, sent
  nothing, and named a button that only the first page of a computer without
  an ID has. The notice over the chats now has two:
  - *Link this device* - both computers work, each with a key of its own;
  - *Recover my ChatCube ID* - this computer becomes the main device, by the
    link that is e-mailed to your ID's confirmed address; the other one is
    told that it is none any more, and can be linked again. Recovery need not
    have been turned on for it: this computer still has your ID's key (your
    relay has to be 1.17.0 or later). If your ID had another main device
    before, it works once none of your devices was connected for seven days.
  - Either way your chats, your password and what you wrote meanwhile stay
    on this computer; the messages that waited go out once it is connected.
- *Settings > Networks > Devices* on such a computer says the same, where it
  used to show the computer as the main device.
- A relay that has a trouble of its own while a computer signs in is no
  longer reported as "your main device is another computer".

#### 2026-12-28 *0.1.88*
- **Share screen: each screen by its picture and its name.** The menu shows a
  laptop or a monitor with its number and says *Screen 2 - DELL U2720Q, 27″,
  3840 × 2160* in place of the number and the resolution alone.

#### 2026-12-28 *0.1.87*
- **ChatCube for Android can be downloaded from the GitHub releases**, without
  signing in, and a newer version installs over the old one and keeps its
  data. A test build installed before has to be uninstalled once, which removes its chats from the phone.
- **Android: the System look follows the phone's dark mode**, and the texts that
  take the theme's size follow the text size set in the phone's settings.

#### 2026-12-28 *0.1.86*
- **Logging a lost device out says when its e-mail could not be sent.** *Log out
  now* and *Ask to be let back in* (*Settings > Networks > Devices*) said that a
  link was e-mailed before the relay had tried: with a mail server that was down
  or refused it, the owner of a stolen device waited for a link that never came.
  The relay now waits for its mail server's answer (1.16.1: 503 `not_sent`), and
  ChatCube says that nothing was logged out - and, for a linked device, that the
  main device can remove it without an e-mail. In all languages.
  - An older ChatCube shows the relay's own words, in English. A mail server that
    takes longer than 20 seconds is not waited for, as with the links that
    confirm an address.

#### 2026-12-28 *0.1.85*
- **The code that confirms a phone number can come through BudgetSMS** (relay
  1.16.0). Whoever runs a relay sets `CHATCUBE_RELAY_SMS=budgetsms` and the
  account's `CHATCUBE_RELAY_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`;
  `_FROM` is the sender the SMS shows (`ChatCube`). Twilio and the webhook
  stay. BudgetSMS' answer is read, not only its HTTP status, so an SMS it
  refused is logged with the reason, and the id of one it took is logged too.
  - The relay's own lines below a warning now reach its log; they were written
    nowhere.
- **An e-mail or an SMS that could not be sent is said.** ChatCube waited for a
  confirmation link or a code that never came. The relay now waits for its mail
  server's and its SMS gateway's answer, and *Edit profile* says under the
  address or the number that nothing could be sent, with *Send again* in place
  of *Check* or the field for the code; saving a change and *Send again* say it
  too, and the status line does after signing in. In all languages.
  - Relay 1.16.0: `email_link_failed` and `phone_code_failed` in the profile
    (database versions 14 and 15), and 503 `not_sent` from `verify/resend`. An
    older ChatCube shows the latter's text; with an older relay, ChatCube is as
    it was. A mail server that takes longer than 20 seconds is not waited for:
    how it ended shows the next time the profile is read.
  - An address a mail server refused is no longer in the relay's log in full.

#### 2026-12-28 *0.1.84*
- **Fixed:** a message written in the moment a logged-out device was let back
  in could miss that device for good - whoever wrote it had not heard yet
  that the device was back, and made no copy for it. ChatCube now keeps such
  a copy and asks the relay: a device that is back gets the message, or the
  file, all the same. What is written while a device really is logged out
  still does not reach it, then or later. Works with the relay as it is.
- **Fixed:** a direct connection between two devices sometimes did not open
  although both were there, and was then left alone for a minute - most often
  with a device that had just been linked or had just come online. ChatCube
  waited for an answer to an offer that had never arrived, and turned down
  the other device's own. Messages went through the relay meanwhile, so none
  was lost. The connection now opens as soon as both devices are there, also
  when both begin one at the same moment. With a ChatCube from before this on
  the other side it can still happen.
- **Files over 64 MB come with your earlier chats.** A device you link later,
  and copy your chats to, fetches such a file from the cloud storage it was sent
  through when you open it - your other devices can be switched off. For that,
  ChatCube keeps the file's key with the message, in its encrypted record, and
  forgets it when the message or the chat is deleted. A file that is not in the
  storage any more opens on the device that has it.
- **Files up to 2 GB, through your ULTRA OS Cloud.** ChatCube Direct sent
  files up to 64 MB. A larger one now goes through the cloud storage of your
  ULTRA OS account, when its plan has that: ChatCube encrypts it on your
  computer with a key of its own, stores it there, and sends the key in the
  encrypted message. Neither the storage nor ULTRA OS can open it or see its
  name, and whoever receives it needs no account.
- **Settings > Networks > Cloud storage** signs in, shows how much is used and
  how much of that by ChatCube, and lets you switch it off or have ChatCube
  delete what it stored after 30 days, 90 days, half a year or a year. Deleting
  a message for everyone deletes its file there at once.
- **A file that is too large says so before it is sent**, with what it needs -
  signing in, a larger plan, more room - and the way there. It stays beside the
  message field meanwhile.
- **A transfer that breaks off goes on by itself**, also after ChatCube was
  closed: a download where it was, an upload from its beginning. On a phone
  large files can be fetched, not sent yet.
- **Fixed:** a message written in the moment somebody linked a new device
  could miss that device for good - whoever wrote it had not heard of the
  device yet, and nobody sent it there later. The new device now gets such a
  message, file, change or deletion all the same, from others and from its
  owner's other devices. What was sent before it was linked still does not
  reach it. Works with the relay as it is.
- **Fixed:** a message that was waiting for a main device which its owner
  replaced meanwhile could stay undelivered; it now goes to the new one.
- **Fixed:** deleting a chat now also removes the copies of your messages
  that ChatCube keeps until the other side has confirmed them.

#### 2026-12-27 *0.1.83*
- **Several devices: your earlier chats come along.** A device you link
  asks *Copy your chats to this device?* - everything, the last 30 days, or
  not now. One of your other devices then sends them over a direct link
  between the two; nothing of it passes the relay. The newest messages come
  first, chat by chat, and stand where they belong, above what the device
  received since. ChatCube has to be running on both devices while it
  copies; after a break it goes on by itself, from another of your devices
  when the first is not there, and says so when none is (*Open ChatCube on
  another of your devices to bring your earlier messages here*). Start,
  widen or stop it later under Settings > Networks > Devices, in this
  device's *Manage* menu. Previews of pictures come with the messages; a
  file, picture, video or voice message itself is fetched from the other
  device when you open it, and ChatCube says when it is on a device that
  is not running. A device that was switched off for longer than the relay
  keeps messages (30 days) asks your other devices for what it missed, by
  itself. A device you logged out is sent nothing. Between two devices that
  are not on one network this needs ChatCube relay 1.15.
- **Several devices: getting ready for the history to come along.** Every
  message now has a place in its chat - the order it arrived in - kept in
  ChatCube's record, so that older messages brought from another of your
  devices will stand where they belong instead of at the end. Nothing looks
  different yet: chats, their last line and the search show the same order
  as before. The record is brought up to date when ChatCube first opens it
  (a moment for a long history). ChatCube relay 1.15 lets two of your
  devices set up a direct link through it when they are not on one network,
  which is the way the history will go.

#### 2026-12-27 *0.1.82*
- **ChatCube no longer waits for its own network before it shows anything.**
  When the relay could not be reached, the window stayed on *Could not
  connect*, and Matrix, Telegram and the other messengers were not even
  signed in. Now they sign in as soon as your ID is open, and your chats
  show: at once when the relay refuses or another messenger is there, after
  five seconds at the latest when nothing answers. A password or a code
  still comes first, before anything is shown.
- While ChatCube's own network is not connected, a notice over the chats
  says why, with *Try again*; it also tries again by itself, after 15
  seconds and then less and less often. Your ChatCube chats can be read
  meanwhile, and what you write goes once it is connected.

#### 2026-12-27 *0.1.81*
- **Translate a message on your own device.** Turned on in *Settings >
  Handling > Translation* (it is off at first), a message's menu has
  *Translate*: the translation appears under the message's own words, marked
  as an automatic one. No words leave the device - no server, no AI chat
  model.
  - German, English, French, Portuguese, Russian and Spanish, each into each.
  - A language is downloaded once, and only after ChatCube has asked, with its
    size (about 65 MB, Russian 76 MB) and where it comes from. A download can be
    cancelled and goes on where it stopped; the Settings page removes a
    language again.
  - ChatCube finds out which language a message is in. Where that is not
    clear, the menu asks; where it was wrong, *It is written in* corrects it.
  - Not on iPhone and iPad yet.

#### 2026-12-26 *0.1.80*
- **Earlier messages come when you scroll up.** A chat opened with its
  newest 200 messages, and what was before them could only be found by
  searching or by going to a replied message. Scrolling up now brings the
  earlier messages, a page at a time and before you reach the top, back to
  the chat's first message - on every network. You stay where you are
  reading while they come, and a new message still arrives at the end.

#### 2026-12-26 *0.1.79*
- **ChatCube is packaged for the Mac App Store.** `package-macos.sh --mas-app
  ChatCube` makes `ChatCube-MacAppStore-<version>-arm64.pkg` in `dist-mas/`:
  the bundle identifier is `eu.ultraos.chatcube`, exactly the identifier of
  the App Store Connect record the iOS app already uses, and the bundle runs
  in the App Sandbox with what ChatCube needs (network client and server,
  files the person picks, printing, camera, microphone, location). The
  version is ChatCube's own and the build number is the CI run's. Signal is
  left out, because its signal-cli is a program the sandbox does not run, and
  so is *Edit in UltraPaint*. The macOS arm64 row of the build makes the
  package. It is signed for the store when the `MACOS_APPSTORE_*` secrets are
  there, and a dispatch with **mac-app-store** uploads it to App Store
  Connect. See `Apps/ChatCube/macos/README.md`.
- ChatCube is now also in the macOS DMG's `UltraCanvas` folder, with its
  provider modules and TDLib in `Contents/PlugIns/UltraIM`. Its Info.plist
  gives the reasons for the camera and the microphone, and lists
  `_chatcube._tcp` for finding ChatCube Direct on the local network.

#### 2026-12-26 *0.1.78*
- **Several devices: a call rings on all of them.** A call to you now rings
  on every device your ID is on. Answer on one and the others stop ringing;
  decline on one and they stop too; a call the caller gave up is missed on
  each. You can call from a linked device as well - until now only the main
  device called and was called. The call itself is between the two devices
  that take it, and no other device, of either person, can end it.
- **Several devices: groups from any of them.** A linked device now makes
  a group, adds people, takes them out, and opens or closes it - until now
  all of that was the main device's. It signs each change itself and shows
  that it is one of your devices; the others in the group check that as
  they check every change. Needs ChatCube relay 1.14: with an older relay a
  linked device tells you to do it on the main device, which works as
  before. The note under *Settings > Networks > Devices* says what a linked
  device does now.
- **Several devices: each device connects directly.** A direct connection
  is now between two devices, not two people: a linked device has its own
  with each device of the person you chat with, and a message goes straight
  to every device of theirs that is online instead of through the relay.
  Until now only main devices connected directly, and everything for or
  from a linked device went through the relay. Setting a connection up is
  the device's own doing - signed with its key and naming the device it is
  for - so no other device, and no relay, can open one in its name. A
  device that is switched off is not asked for a connection with every
  message. Calls are still made between main devices, and your own devices
  do not connect to each other directly yet.
- **Several devices: at home, on the local network.** A linked device now
  takes part on the local network like your main one - each device proves
  itself with its own key and your ID's certificate for it - so it finds
  the people near you, and they find it, with no relay. Your own devices
  find each other there too and connect directly: what you write or do on
  one is on the other without passing the relay. A device you have removed
  is not let in, although it can still show its certificate. The form that
  links a device has the box *Also find people on this network* for it.
- **Several devices: logging a device out with an authenticator's code.**
  Until now a lost or stolen device was logged out from another one by a
  link e-mailed to you - little help when your e-mail can be read on the
  very device that was taken. On the main device, *Settings > Networks >
  Devices > Manage > Confirm device logouts with an authenticator* now sets
  up an authenticator app for it: from then on *Log out now* asks for the
  six digits it shows and logs the device out at once, and no link is
  e-mailed. A main device that was logged out comes back the same way.
  Needs ChatCube relay 1.14.
- **Fixed:** the links for logging a device out were limited to five an
  hour for the whole ChatCube ID, so a stolen device could use them up and
  keep you from logging it out. Each device has its own five now.
- **Several devices: what you do to a chat on one holds on the others.**
  Read a chat on one device and it is read on your others - the count
  beside it goes, and a message that reaches a device later comes in as
  read. A message deleted for yourself, a chat with one person that you
  delete, and somebody you block or let out of it are the same on all your
  devices at once. It travels sealed between your own devices, and nobody
  else is told; the person you chat with still sees once that you read
  their message. A request from somebody you have not let in is not marked
  read this way.

#### 2026-12-26 *0.1.77*
- **Add members by ticking them.** *Add members*, in a group's right-click
  menu and in its editor, no longer asks only for pasted IDs: a small window
  lists the people of your chats on the group's network who are not in it
  yet, each with a box to tick, and keeps a field for anyone else's ID or
  address. *Add* (or Enter) adds them all; Cancel or Escape closes it. When
  the network refuses, the window says why and stays open to correct it.
  From the editor, the window opens over the editor.
- The new group's form and *Add members* share one tick list: five people
  in sight and the rest scrolling, those of one network at a time.

#### 2026-12-25 *0.1.76*
- **The date stays in sight while you scroll.** When a day's own date line is
  scrolled out of the chat, its date floats at the top centre, over the
  messages, so you always see which day the messages at the top are from. The
  next day's line pushes it out as it comes up, and with the day's own line
  in sight nothing floats.

#### 2026-12-25 *0.1.75*
- **Copy several messages at once.** *Copy* on a message - the icon in the
  bar over it, and *Copy text* in its menu - now chooses messages the way
  *Forward* does: a box appears beside every message, the one you asked on
  ticked, and a click ticks more. Where the message field was, a bar says
  how many are chosen and has a **Copy** button; it (or Enter, or Ctrl+C)
  puts them on the clipboard, and x or Escape stops with nothing copied.
  - One message is copied as its words. Several are copied in the chat's
    order, a line each with its time and who wrote it - `[14:05] Anna: the
    words` - and with the date when they are not all of one day.
  - *Settings > Handling > Copy messages* has a switch for the Copy icon
    over a message and one for *Copy text* in the menu: off, that Copy
    copies the one message at once, as before.
  - Part of a message's words selected with the mouse is still copied at
    once, and Copy on a picture still copies the picture.

#### 2026-12-25 *0.1.74*
- **A device can be removed, signed out and logged out - and a lost main
  device no longer costs your ChatCube ID.** *Settings > Networks > Devices*
  has a *Manage* menu beside each of your devices.
  - **Remove** (on the main device): the linked device is off your ID. It
    receives nothing more and is told so the moment it connects; it is then
    a ChatCube with no ID and can be linked again. You choose whether it
    should also delete the chats kept on it.
  - **Sign out of this device** (on a linked device): the same, from the
    device itself.
  - **Log out now** (on any device, about another one - the main device
    too): for a device that is lost or stolen. Your relay logs it out at
    once: it is let in no more and is sent nothing. You confirm it by a link
    the relay e-mails to your ID's address - nothing happens before - so
    give and confirm an address in *Edit profile*. The main device lets a
    device back in or removes it for good; a main device that was logged
    out by mistake asks to be let back in itself, confirmed the same way.
  - **The spare key.** On the main device, *Keep a spare key on it*
    beside a linked device: ChatCube draws a passphrase of six
    words, shows them once to write down, and has them typed back. That
    device then keeps a copy of your ID's key that only the six words open.
    Should the main device be lost, *Make this the main device* there, with
    the six words: the same ID and the same chats, and the device that was
    main is out.
  - Your contacts see one line in their chat with you when a device of
    yours is removed or your main device changes.
  - Logging a device out needs relay 1.13; the rest works with 1.12.

#### 2026-12-25 *0.1.73*
- **One ChatCube ID on several devices.** A second computer or phone can now
  be linked to your ChatCube ID and chat as you.
  - **On the new device**, choose *Link this device to my ChatCube ID* on
    ChatCube's first page. It shows a pairing code (and the same as a QR
    code).
  - **On your main device**, open *Settings > Networks > Devices*, type the
    code and choose *Link a device*. Both devices then show the same
    six-digit number: when they do, say so on both, and the device is linked.
    If the numbers differ, somebody may be between the two - say no.
  - The new device receives your messages from then on (not the earlier
    ones), and what you write on one device appears on the others as yours -
    texts, pictures and files, edits and what you take back.
  - Your ChatCube ID's key stays on the main device: a linked device has a
    key of its own and never gets the ID's. For now a linked device makes
    no calls, makes no groups and does not change a group's members - that
    is done on the main device.
  - Your contacts see one line in their chat with you - *… linked a new
    device* - and every device of yours tells you at once when one is
    linked. What you call a device nobody else sees.
  - A device cannot be removed yet: link only devices you keep. Removing
    one, and logging out a lost one, come next.
  - Needs relay 1.12.

#### 2026-12-25 *0.1.72*
- **Each device signs in by itself, and every message is sealed for a device.**
  The next step towards one ChatCube ID on several devices. You still see
  nothing of it - no second device can be linked yet - but underneath, your
  computer or phone now signs in with a key of its own, and a message for you
  is sealed for that device, not for your ID.
  - **ChatCube and its server are updated together.** This version needs
    relay 1.11, and relay 1.11 takes no older ChatCube: an older one is told
    to update, and this one says so when the server is older.
  - Messages still on their way when you update are asked for again by
    themselves and arrive a moment later.
  - *Recover my ChatCube ID* on another computer now makes that computer the
    ID's main device; the computer it replaces can no longer sign in.
  - A copy of your ID's key on another computer is no longer enough to sign
    in as you: that computer is told that the ID's main device is elsewhere.

#### 2026-12-25 *0.1.71*
- **The ground for using one ChatCube ID on several devices.** Each computer
  or phone now has a key of its own beside your ID's key, and your ID keeps a
  signed list of its devices that no server can add to. You see nothing of it
  yet: linking a second device comes with the next versions. Your ID, your
  contacts and your chats stay as they are.
  - The server (relay) needs version 1.10 to keep the list; with an older one
    ChatCube keeps it on the device alone.

#### 2026-12-24 *0.1.70*
- **A security code two people can compare.** A click on somebody's name over the
  chat now also shows a code of 60 digits. Read it to each other, face to face or
  in a video call: when both of you see the same one, your messages reach this
  person and nobody in between. *We both see this code* keeps that, with the day,
  and the chat says *verified* beside online or offline; *Undo* takes it back.
  - The same window says when every message between you has a key of its own, so
    that a key stolen later does not open old messages.
  - For ChatCube's own contacts. Both people need this version to see the code.

#### 2026-12-24 *0.1.69*
- **Calls connect when their signals cross.** Network candidates that arrive
  before the offer or answer (the local network and the relay carry a call's
  signals at once) are kept until it is there, instead of being dropped - the
  call no longer fails to connect then.
- **A video call to a ChatCube that cannot show video** goes on as a voice
  call, both sides told so, instead of failing.
- **A missing microphone or speaker is said in the call bar**, not only in the
  status line; "No camera" shows in every language. A call that cannot
  connect says when the relay gave no TURN server.
- **One account on several ChatCubes:** when one of them answers or declines a
  call, the others stop ringing ("answered on another device") instead of
  ringing on and then showing a missed call.
- **ChatCube relay 1.9.1:** `/healthz` says whether calls get a STUN and a
  TURN server (`"calls":{"stun":true,"turn":true}`), and the relay warns at
  start when it has no TURN server - without one, calls between two
  different networks ring, are answered and never connect.
- **Copy a picture, or edit it in UltraPaint.** The hover bar's Copy, and
  *Copy picture* in a picture's menu, put the picture itself on the clipboard,
  ready to paste into another program; before, Copy was greyed out on a
  picture without words. *Edit in UltraPaint* opens a copy of the picture
  there; the one in the chat stays as it came.
- **Messages written in Markdown show formatted.** A message pasted from a
  document, a note or an assistant's answer shows its headings, bold, italic
  and struck words, lists and task boxes, quotes, code and code blocks,
  tables and links as they are meant to, without their marks - on every
  network, the ones you send and the ones you get. A lone `*word*` or
  snake_case name stays as written. A formatted message taller than the chat
  should give one is cut and ends with *Show the whole message*, which opens
  it whole, scrolled, in a window of its own. The message menu has *Show the
  whole message* and *Save as Markdown…*, which saves its words as they were
  written into a `.md` file; *Copy text* copies them marks and all.
  *Settings > Messages > Formatting* turns it off.
- **A new message shows at once, and the chime with it.** A chat that
  changed (a message came, it was read) now goes alone to its place in the
  chat list. Before, every change sorted and copied every chat again, members
  and all. With the many chats of a Telegram account, and the several changes
  Telegram reports per message, that held the window up: a message you sent
  appeared late, and the chime of one that came rang before it showed. The
  chime and the notification now come once the message is on the screen, and
  the chime plays without making the window wait for the sound device.
- **Report a chat or a message.** *Report…* in a chat's menu, or in the menu
  of someone else's message, sends it to the network's moderators (Telegram,
  so far). The network asks the questions: a reason from its own list in
  your language, then sometimes a few words.
- **A shared screen across the whole window.** A double-click on the other
  person's picture in a call - a shared screen or a camera - shows it across
  the whole window, the chat out of the way; another double-click or Escape
  brings the chat back.
- **A shared window is followed.** Moved or resized, what goes out moves with
  it; closed, the share ends.
- **Long plain messages are cut too**, like formatted ones, with *Show the
  whole message* under them.
- **A picture saved in UltraPaint is offered back.** After *Edit in
  UltraPaint*, saving there puts the picture over the message field of its
  chat, ready for *Send*.
- **Share your screen in a call.** *Share screen* in the call bar shows the
  other person the whole screen (each monitor by its number and size) or a
  window or an area picked as for a screenshot - about ten sharp pictures a
  second, up to 1920 × 1080, so text can be read. *Stop sharing* ends it. The
  other person's screen takes most of the window. It works in voice calls
  too, with a ChatCube that can show a screen; with an older one, in video
  calls.
- **Block in Telegram groups.** The group's creator can now block a member
  of a Telegram group from the member menu or the group editor, as on
  ChatCube's own network. On Telegram this is a ban: the member is taken out
  and cannot come back through an invite link until unblocked. The editor's
  *Blocked* list shows a supergroup's banned members, each with *Unblock*.

#### 2026-12-24 *0.1.68*
- **Old messages stay secret even if a key is stolen later.** Every ChatCube
  message now has a key of its own, which both sides throw away once it was used.
  Whoever recorded your encrypted messages and gets hold of your key or your
  computer later cannot open what you had already read by then. Before, the same
  key opened everything two people ever wrote to each other.
  - **A future quantum computer does not open them either:** the keys are also
    made with ML-KEM-768, the method standardised against it (FIPS 203).
  - Nothing to switch on. Both people need this version; with somebody who has an
    older one you chat as before, and the protection begins by itself with the
    first answer after they update.
  - If your computer lost its message record, messages still on their way are
    asked for again by themselves, and the sender's ChatCube sends them once
    more.
  - What it does not cover: the history on your own computer (it is encrypted
    there, and opens with your key vault), and voice and video calls, which have
    their own encryption without the protection against quantum computers.
- **An older server that has no public groups is recognised again**, so ChatCube
  says that it needs a newer one.

#### 2026-12-24 *0.1.67*
- **Nobody reaches you just because they know your ID.** Whoever is new asks
  first: their chat says *Wants to chat with you*, with *Accept*, *Delete* and
  *Block* where the message field would be. Until you accept, they do not see
  whether you are online or when you last were, that you read them, or your
  picture; they cannot call you or learn your internet address, and only their
  first ten short messages are kept. Before, a stranger could do all of that at once, as often as they
  liked.
  - *Block* is also in a chat's right-click menu, and *Settings > Messages >
    Blocked people* lists whom you blocked, each with *Unblock*. They are not
    told.
  - Somebody who takes the name of one of your contacts is shown with the
    beginning of their ID, so the two cannot be mixed up.
  - Being put into a group by a stranger asks in the same way.
- **Nobody can be slipped into a group.** The members of a group now sign who is
  in it, and your messages are encrypted for these people only. Before, whoever
  ran the server - or broke into it - could add a reader without anyone
  noticing. If the server lists someone no member added, the chat says so, and
  they are sent nothing. The chat also says who added, removed or left. Needs
  ChatCube relay 1.8.0; an existing group is converted by itself.
- **A member of a group can no longer change somebody else's file** by sending
  parts of it, and **an old version of an edited message cannot be brought back**
  by the server.
- **Your ChatCube messages and contacts are encrypted on the computer.** They were
  readable by any program, and by other users of the computer. The key is in your
  key vault, so with a password set the messages open only after you sign in. An
  existing history is encrypted at the next sign-in. The pictures and files you
  received stay ordinary files, now readable by you alone.

#### 2026-12-24 *0.1.66*
- **The Edit profile and account windows open over ChatCube's window.**
  Both now open centred over the main window, on the monitor it is on, as
  the group window does, instead of at a place worked out by hand. That place
  could fall half off a screen, or on another monitor than the window they
  came from.

#### 2026-12-22 *0.1.65*
- **A click on the picture or the name over a chat shows who it is with.** For
  a person a window with their picture, name, ChatCube ID (or the address on
  another network) with a button to copy it, whether they are online, and when
  they were last online; it follows them while it is open. For a group the
  *Group settings* open, as from the chat's menu.
- **When someone was last online** is shown for ChatCube contacts (it needs
  ChatCube relay 1.7.0 or later, which starts keeping it), Telegram and Matrix.
- **You decide whether others see yours**: *Settings > Messages > Last online*.
  Off, the relay deletes the time it kept and keeps none. The choice belongs to
  your ChatCube ID, so it holds on every device. It is on until you turn it off.
- **Group settings: the title is no longer cut off.** In a group with several
  members the page was taller than the window, and the title alone gave way: its
  lower half and the line with the number of members were gone. A long name
  wraps.
- **Group settings: the members scroll in a list of their own, with a search by
  name over it.** Of a big Telegram group, which lists only its first members,
  the window says that only those are searched.
- **A contact who came or went while ChatCube was reconnecting to the relay is
  shown as they are now**, not as they were before the connection was lost.

#### 2026-12-22 *0.1.64*
- **iPhone, iPad and Android: text can be pasted into the message field and
  every other text field, and copied from it.** Press and hold the field for
  Cut, Copy, Paste and Select All; a double tap selects a word first. On an
  iPhone or iPad it is iOS's own menu. A picture on the clipboard is pasted
  into the message field as Ctrl+V does it.
- **iPad: part of a message can be copied.** *Select text* was offered only in
  the phone layout; press and hold a message to find it in the wide layout
  too.
- **Selecting part of a message no longer needs a quick finger.** In *Select
  text*, a finger that rested for half a second before it dragged opened the
  message's menu again instead of selecting.

#### 2026-12-22 *0.1.63*
- **Videos play larger.** A video opened in a chat takes about two thirds of
  the chat's height instead of a small strip of always the same height: a
  portrait video in a full-size window is shown with more than twice the area.
  - The bar between the messages and the video is dragged to make it larger or
    smaller; ChatCube keeps the size for the next one.
  - **Full screen**: the button at the end of the player's controls, or a
    double click on the picture. Esc, the button or another double click leads
    back; Space pauses, the arrow keys go 5 seconds back and on. The video
    plays on through all of it, and a call coming in ends full screen, so that
    it can be answered.
  - The message whose video was opened stays in sight, and a chat that was at
    its newest message stays there when the video opens or closes.
- **Many messages at once no longer freeze the window.** After a few hundred
  messages in a few seconds - a busy group, or everything that waited while
  the computer was off - ChatCube stood still for minutes before it showed any
  of them: it opened its key vault, which is slow on purpose, several times
  for every message, only to see whether somebody is signed in. It now
  remembers that. 230 messages appear at once, and a single message costs
  far less work too, on every network.
- **A reply shows the picture it answers.** The quote at the top of a reply
  has the photo - or the video's preview, under a small play mark - as a
  small rounded picture beside the name and the words; a file, sound or a
  place has a mark of what it is. A click on it opens the photo full size,
  plays the video or opens the file. The bar over the field shows the
  picture too while you write the reply. A photo without a caption is quoted
  as "Photo", no longer as "A message not shown here".
  - In a ChatCube chat, whose history is on the device, the picture is there
    however far back the message is (the last 2,000 before those loaded); on
    the other networks as long as the message is among those loaded.
- **A click on a quote goes to the message it answers**, so all of it can be
  read: the chat scrolls there and lights it for a moment. A message older
  than those loaded is looked for in the chat's history, page by page, and
  shown with everything after it; from a search's matches the whole chat
  comes back first. The message's menu has it as **Go to the replied
  message**. A message that was deleted, or is too far back, is said so in
  the status line.
- **The context menus have icons.** A set of 38 line icons drawn for them
  (`media/icons/chatcube/menu/`): the menus of a message, of a chat with
  its members' and groups' submenus, of a network's row, and the question on
  which network to add someone - as menus and as the phone's sheets. They
  take the colour of the words in the light and the dark look; what deletes,
  blocks or leaves is red.
- **"Sent but not yet received"** instead of "Sent - not on their device
  yet" for a message that has one tick, in every language.
- **React to Telegram messages.** A click on a reaction under a message - in
  a channel, a group or a chat - gives the same one, and another click takes
  it back; the one you gave is shown in the accent colour.
  - **React**, the smiley at the start of the icons over a message and the
    first entry of its menu, lists the emoji the chat allows, for a message
    that has no reaction yet or for one that is not there.
  - Telegram allows one reaction per message (more with Premium), so a new
    one takes the place of your last.
  - ⭐ is Telegram's paid reaction, bought with Telegram Stars. A click on it
    spends nothing and says that it is given in the Telegram app.
- **Reactions are always drawn in colour**: a heart is red, no longer a black
  sign of the text font.

#### 2026-12-20 *0.1.62*
- **iOS: App Store Connect refused the ChatCube upload.** The app was built
  as `<prefix>.ChatCube` (`eu.ultraos.ChatCube` in CI), while its App ID and
  App Store Connect record are `eu.ultraos.chatcube`; App Store Connect
  compares the `.ipa`'s `CFBundleIdentifier` with its record in case too and
  refused it ("The bundle identifier cannot be changed from the current
  value"), whatever `altool --bundle-id` said. The identifier is now
  `<prefix>.chatcube`, lower case like the Android package
  (`org.ultraos.chatcube`); the simulator runs in `ios-build.yml` launch it
  by that name. A development build installed before sits beside the new one.

#### 2026-12-18 *0.1.61*
- **A file's name in a message is no longer bold.** A file sent or
  received shows its name and size in the same weight as a message's
  words, as a picture's caption does.
- **Reactions are shown under a message.** Each emoji people reacted
  with is a small pill under the message's words, with how many chose it
  (👍 116, ❤️ 5), the most chosen first; many pills wrap onto further rows,
  and they follow along as people react. Every network that has reactions
  shows them:
  - **Telegram**: a channel's posts show their readers' reactions,
    Telegram's paid star (⭐) first; a Premium custom emoji is left out.
  - **Matrix, Signal, XMPP** (XEP-0444) and **IRC** (IRCv3 servers): the
    reactions people send from their own apps.
  - **Mattermost** and **Zulip**: the reactions on a post or message; an
    emoji the server made itself shows by its name (`:partyparrot:`).
  - **Mastodon**: a status's favourites as ⭐, and on Pleroma or Akkoma its
    emoji reactions.

  ChatCube Direct has no reactions, and reacting from ChatCube is not
  there yet.
- **A notification on Windows shows ChatCube's icon, not UltraDesktop's.**
  A new message's notification carries the sender's picture and ChatCube's
  own icon apart: where Windows shows it as a balloon and cannot draw the
  picture (a JPEG), it shows ChatCube's icon instead of that of the program
  hosting the notifications, and a toast is headed with ChatCube's icon, not
  the picture of the first person who wrote.
- **Telegram's chats carry Telegram's logo.** The mark at an avatar's
  corner in the chat list, and before the name over an open chat, is now
  Telegram's blue logo in its own colours, like ChatCube's own mark, not a
  one-colour outline. It is a 256-pixel picture, so it is sharp on a
  high-density (Retina) screen too.
- **Video previews: a video without a picture gets one.** A video that
  came without a preview picture showed only a grey box. ChatCube now
  makes one from the video's own frame: at no cost when the video is on
  this computer already, and otherwise by fetching the video in the
  background when the new *Settings > Handling > Video previews* allows its
  size - videos up to 10 MB by default, or up to 50 MB, every video, or
  none (one whose size the network does not say counts as large). Two
  videos are fetched at a time, the open chat's only, the newest first; a
  video fetched for its picture stays, so playing it starts at once.
- **A preview that is a clip becomes a picture.** Telegram lets a sender
  give a video an MPEG-4 preview, which showed as a grey box: a frame of it
  is now the picture.
- **Mastodon videos show the server's preview picture.** The frame the
  Mastodon server makes of every video is fetched with the message,
  without fetching the video.

#### 2026-12-18 *0.1.60*
- **Messages can be forwarded.** *Forward* is in a message's right-click
  menu (press and hold on a phone) and among the small buttons over it.
  It turns the chat into a list to choose from: each message has a box
  beside it, the one *Forward* was asked on is ticked, and a click on
  another message ticks it too (or takes its tick away). A bar in place of
  the field says how many are chosen; **x** or Escape gives up, and its
  **Forward** button asks where they go:
  - **the network**, when more than one is signed in with chats to send
    to (with one, this step is skipped);
  - **the chats** of that network, each with a box, with a search over
    their names - tick one or several;
  - what is being forwarded, and a field to **add a message** of your own,
    which goes after the forwarded messages to every chat ticked.

  **Send** forwards the messages in the order they are in the chat. A
  picture, video, voice message or file not on this computer yet is
  fetched first. The messages go as new messages from you: the networks
  are not told that they were forwarded.
- **The group editor opens over ChatCube, on its monitor.** It used to
  work out its place from the main window's position, 20 pixels below its
  top edge. It now opens as a window of the main window, centred on it,
  as the other windows ChatCube opens should.

#### 2026-12-18 *0.1.59*
- **The number of new messages is on ChatCube's icon on Linux too.** Until
  now only Windows (the taskbar button) and macOS (the Dock icon) showed it;
  on Linux only the title said "(3) ChatCube". Now KDE Plasma's task
  manager, the GNOME Dash to Dock / Ubuntu Dock, Plank and Latte show it on
  ChatCube's icon (the framework's change). The title still says it, for a
  panel that shows no numbers; *Settings > Messages > New messages* says so.
- **UltraDesktop shows the number too**, on every system: ChatCube
  publishes it as a desktop notice ("ChatCube") whenever it changes and
  takes it back when it closes, and UltraDesktop shows it on the Chat item
  of its info panel and on ChatCube's taskbar button or pin.

#### 2026-12-18 *0.1.58*
- **Telegram: pictures, videos, files and voice messages are sent.** Every
  one of them ended as *Not sent*, with the reason `400 InputFile is not
  specified`, because the Telegram library ChatCube ships (TDLib 1.8.69)
  expects the file in a different place in the request than ChatCube put
  it. ChatCube now sends it where the library in use reads it. Text
  messages and ChatCube's own network were never affected. What failed
  this way has to be sent once more.

#### 2026-12-17 *0.1.57*
- **Windows: the unread count on ChatCube's taskbar button is easier to
  read.** The digits are larger, and the button shows the count up to 99
  (it used to show 9+ above nine). Above 99 it shows a plus.

#### 2026-12-17 *0.1.56*
- **The hover buttons no longer cover a message's words.** The small icons
  over a message (Reply, Edit, Copy, Delete, Download) stood 16 px into the
  bubble's top right corner, over the first line - a click on a link that
  started there hit the buttons. They now stand on the bubble's top edge
  from above, over its edge and padding only; when there is no room above
  (the message at the top of the chat) they stand under its foot, and the
  date's tooltip goes under them.
  - A click on a message that was not sent shows why half a second later,
    once it cannot be a double click's first any more; a double click there
    selects a word and shows no report, where it showed the report first.
  - The Android emulator test now double-taps the first word of such a
    message - two taps from one `monkey -f` script, 80 ms apart, since each
    `adb shell input tap` is too slow on Android 11 - and checks that
    *Select text* starts with that word chosen, that no report comes up, and
    that **Done** ends it.

#### 2026-12-17 *0.1.55*
- **A double-click on someone else's message selects a word.** On words
  you cannot change - someone else's message, or one of yours that cannot
  be edited - a double-click selected nothing. It now selects the word under
  the pointer, as in other text: letters and digits of any script, with an
  apostrophe inside a word (*don't*, *l'été*); on a punctuation mark that one
  mark, on a space nothing. Ctrl+C (Cmd+C) or **Copy selection** then copies
  it. A double-click on one of your own messages still opens it to edit, and
  one on a link opens the link once, as its first click did.
  - On a phone a double tap on such a message's words starts **Select text**
    with that word chosen, so the bar's **Copy** is at hand.
  - A finger that slides off a link no longer selects words outside
    **Select text**; it scrolls the chat, or does nothing.
  - The Android emulator test now sends a message with a link, checks that
    a finger's drag from the link opens nothing and that a tap on it opens it
    (ChatCube writes `ChatCube: link opened <address>` to the debug log), and
    that ChatCube is still running when it comes back to the front.

#### 2026-12-17 *0.1.54*
- **Links in messages open, and part of a message can be copied.** A web
  address in a message (`https://`, `http://`, or one starting with `www.`)
  was plain text. It is now drawn as a link, in the accent colour and
  underlined, and a click on it - or a tap on a phone - opens it in the
  browser. The sentence's full stop or comma after it, and a closing
  bracket it did not open, stay out of the link.
  - A drag across a message's words selects part of them, on a tint; Ctrl+C
    (Cmd+C), **Copy selection** in the message's menu, or the hover bar's
    Copy puts only that part on the clipboard. Escape or a click elsewhere
    lets the selection go. The pointer is a hand over a link and the text
    cursor over words.
  - On a phone a finger's drag still scrolls the chat; press and hold a
    message and choose **Select text** instead. Its words are all selected,
    a drag across them chooses fewer, and in the field's place a bar offers
    **Select all**, **Copy** and Done.
  - A click on the words of a message that was not sent still says why; a
    drag across them selects, as on any other message.
  - Six new texts, translated in all 30 languages.

#### 2026-12-16 *0.1.53*
- **Making a ChatCube ID takes two steps.** The first page asked for
  everything at once - name, e-mail, phone, the network box, how this
  device signs in and the passwords - which filled a phone's screen. Now it
  asks for the name alone, with **Next** (and **Recover my ChatCube ID**);
  the second step has the e-mail address and phone number, *Also find
  people on this network*, *Signing in on this device* and its passwords,
  **Create my ChatCube ID** and **Back**, which keeps the name. Each step
  says which it is (*Step 1 of 2: your name*, *Step 2 of 2: keeping your ID
  safe*), and the field that opens it has the focus with its hint still
  showing.
- **ChatCube for Android has been run.** CI now runs the x86_64 APK on a
  phone-sized emulator against a relay of its own: it makes an ID through
  both steps, opens *Chats*, *Me* and *New chat*, makes a group and types in
  its composer with the soft keyboard up, a screenshot of each
  (`scripts/android-emulator-chatcube.sh`, on `main` and on a pull request
  labelled `ci:emulator`). Its first run showed two flaws, both fixed in the
  framework: after **Next** the keyboard closed though the e-mail field had
  the focus, and each tap left the tapped button's tooltip up. The test now
  fails on either.
- **The message field stays above the keyboard on Android.** The keyboard
  used to cover the bottom of the window, composer included, so what was
  typed could not be seen; the window now makes room for it (the
  framework's change).
- **`ChatCube --relay <url>`** sets the relay before it starts and keeps it,
  as *Settings > Networks > Relay* does.
- **An empty *Chats* page says why.** With no chat yet the list's place was
  blank. Now it says *No chats yet* and how to add someone - on a phone with
  a **Start a chat** button that opens *New chat* - and when the search or
  the messengers chosen hide every chat, *No chats match* and what to
  change. It shows once the list has been fetched, so it does not flash up
  while ChatCube starts.

#### 2026-12-16 *0.1.52*
- **A chat keeps what you were writing.** Opening another chat used to
  carry the words in the message field over to it. Now each chat keeps its
  own: the words, a reply under way and the files waiting in the strip go
  with the chat you leave, its row in the list says **Draft:** with the
  first words in red, and opening it again gives them back. An edit you
  start no longer throws away what was in the field: Escape, or saving the
  edit, brings it back. Drafts are kept over a restart, encrypted in the same
  file as the kept chats - never as plain text - and a file that was waiting
  comes back if it is still there. Signed in with a password or a code,
  ChatCube keeps nothing on disk, and drafts last until it is closed. A chat
  that is left or deleted, or a messenger signed out of, takes its drafts
  with it.
- **Which messenger a chat is on.** With chats of more than one messenger
  in the list, each row shows its messenger's logo on a small disc at the
  lower left of the picture (the presence keeps the right), and its tooltip
  names the messenger. The open chat shows the logo before its name at the
  top, whatever the list holds.
- **The Add messenger menu opens at once.** It came most of a second after
  the click, because ChatCube read every network's kept sign-in from its
  vault to build it; a second click in the meantime closed the menu again, so
  the button could look dead. It asks only whether each network is there and
  connected now.
- **A messenger's row says only how many messages are new**
  (*37 new messages*): the number of chats they are in is gone, which leaves
  the name more room.
- **ChatCube on a phone, and on the iPhone.** On a window narrower than 640
  pixels - an iPhone, an Android phone, or a narrow desktop window - ChatCube
  now has a phone layout, and the iOS bundle is offered to iPhones as well as
  iPads.
  - *Chats* opens with a top bar: your picture, which opens *Me*, a pencil
    for *New chat*, and the network doors. A line under it says when a
    network is not connected, and the chat list has a search field that
    finds a chat by its name or its last message.
  - *Me* shows your picture, name, ChatCube ID and networks, with Edit
    profile, Settings and *Messengers*, where a network is added or switched
    off. *New chat* holds the add-by-ID row, a full-width *New group* row and
    the ways to find people. Each page, and an open chat, has a back arrow;
    the Android back key closes a sheet, then the chat, then goes a page back.
  - In a chat, the search is behind a button in the header. The composer
    keeps the emoji, the text and a microphone that turns into Send when
    there is something to send; the rest is in the **+** sheet, shown as
    tiles. Bubbles may use more of a narrow window's width.
  - A message's, a chat's and a network's menu, and the **+** menu, rise from
    the bottom of the window as a sheet; a tap beside it closes it. Press and
    hold opens what a right click opens.
  - *Settings* lists its pages across the window, and a page replaces the
    list, with a back arrow. On a phone it leaves out *Startup* and the
    magnifier. Edit profile and the sign-in page narrow their fields to fit,
    and the sign-in page speaks of "this device" on a phone.
  - Not yet: *Photo or video* and *Camera* tiles in the **+** sheet, and
    swipe to reply.
  - The iOS build starts ChatCube on an iPhone simulator too.

#### 2026-12-16 *0.1.51*
- **The Handling page and the picture messages are translated.** *Transfer
  images* with its three choices, the question *Send the optimized picture
  or the original?*, and what ChatCube says when the profile picture is
  saved or removed were English in every language: 27 texts, now
  in all 30 languages, each read a second time by an independent reader.

#### 2026-12-16 *0.1.50*
- **ChatCube for iPad.** ChatCube now also builds as `ChatCube.app` for the
  iPad, from the same code as the desktop. It is for iPad only: there is no
  phone layout yet, so no iPhone is offered it. As on Android, the networks
  are linked into the app rather than loaded as modules (iOS loads no code at
  run time): ChatCube Direct, Matrix (without end-to-end encryption),
  Mastodon, Mattermost, Zulip, XMPP and IRC. Telegram and Signal are left out.
  The chat list and the open chat sit side by side, in landscape and portrait.
  iOS asks once before ChatCube connects straight to someone on the same
  network. The iOS build makes it for devices (unsigned, and signed `.ipa`
  files or a TestFlight upload when the repository has the signing secrets)
  and for the simulator, and starts it on an iPad simulator. It has not yet
  run on a real iPad. Building and installing it:
  `Apps/ChatCube/ios/README.md`.
  - The providers' registration (`linked/ChatCubeLinkedProviders.cpp`, until
    now `android/ChatCubeAndroidProviders.cpp`) is shared by Android and the
    iPad. `-DCHATCUBE_LINK_PROVIDERS=ON` builds the same arrangement on the
    desktop.

#### 2026-12-16 *0.1.49*
- **The texts that were still English are translated**: 63 in most
  languages, 12 in German - the startup choices, the delivery report's
  lines, the profile picture's messages. Drafted per language and read a
  second time by an independent reader.

#### 2026-12-16 *0.1.48*
- **Your profile picture shows beside your ChatCube ID as soon as it is saved.** When your relay could not be reached at that moment, or refused the e-mail address or phone number saved with it, the picture was kept and sent to your contacts all the same - but Edit profile reported a failure, and the main window went on showing the ChatCube logo (or the old picture) until the next start. The main window now follows at once, and Edit profile says what happened: *Your picture is saved and goes to your contacts. The rest could not be saved: ...*. A relay that is merely out of reach is no failure any more: the profile is stored on this computer and sent at the next sign-in.
- **A contact's new profile picture arrives, also after it went missing on the way.** A picture counted as sent the moment it was queued, so one the relay did not take was never sent again. It now counts once it has left, and every message says which picture its sender has: a ChatCube that has an older one, or lost the file (a cache emptied), asks for it and gets it again, and the picture is back instead of the first letter of the name.
- **One contact the relay does not know no longer stops the others' messages.** What waits for the relay goes in one request, and the relay refuses a request as a whole when one recipient in it is unknown to it - someone you met on the local network only, or an ID from another relay. The rest of that request, pictures and messages for everyone else in it, was dropped with it. ChatCube now sends the others' copies again on their own.
- A click on a messenger's count of new messages (*21 new messages · 11 chats*) switches the chat list to that messenger, as a click on its name does; a second click shows every chat again.
- **A profile picture is saved the moment you choose it.** *Use this picture* in Edit profile saves the picture and sends it to your contacts at once, and *Remove* takes it away at once; it used to wait for *Save profile*, so a picture that was chosen showed in Edit profile while the main window and your contacts had none. *Save profile* is for the name, the e-mail address and the phone number.
- **Profile pictures are kept with ChatCube's data, not in its cache.** Yours and your contacts' were in the cache folder, where anything that empties caches deleted them - and your own is the only copy there is. They are in `direct/pictures` in the data folder now; those already in the cache are moved there at the next start.
- **In a group, someone's older messages keep showing their face after they change their picture.** The messages named the old picture's file, which is deleted when the new one arrives, and showed the initials until the chat was opened again (and after the next start). They show the picture the person has now.
- **Someone who adds you while ChatCube is starting appears at once.** The relay tells a ChatCube that is connected when someone adds it; an add that came in the moment between ChatCube reading its contacts and its connection opening - or while the connection was down - was missed until the next start. ChatCube reads its contacts and groups again whenever the connection opens.
- **A phone number the relay would refuse is refused before anything is saved.** ChatCube accepted up to 32 characters, the relay 24 after the `+`: a number written with many spaces was stored on the computer and then refused by the relay. Both follow the relay's rule now, and a number or address the account already has is not judged again when only the name or the picture changes.
- **Telegram: a contact's picture that could not be fetched is fetched again.** When the download of a profile picture failed (a connection that dropped), ChatCube did not ask for it again, and the contact showed the first letter of their name until the next start. It is tried again at once and, if need be, twice more.
- **The photos, videos and files your ChatCube contacts sent you are kept with ChatCube's data, not in its cache.** Nobody else keeps a copy - the sender's ChatCube does not hold it for you, and the relay keeps nothing once it is delivered - so emptying the cache took them out of your old messages for good. They are in `direct/media` in the data folder now; those already in the cache are moved there at the next start, and the messages find them.
- **Edit profile follows the connection.** Opened while the relay could not be reached, the window said *Your relay does not offer recovery* and showed nothing to confirm, and went on saying so after the relay was back, until it was closed and opened again. It now says the relay cannot be reached while that is so, and reads what the relay says as soon as it answers - without touching what you are typing.
- Telegram: a picture or file asked for at a moment the connection to Telegram's library was not open is asked for at the next opportunity instead of being forgotten.
- **Telegram takes your pictures.** ChatCube handed Telegram the picture file exactly as it was, and Telegram refuses a photo of more than 10 MB, of more than 10000 pixels of width and height together, or in a format other than JPEG and PNG - which is what a camera's or a phone's picture usually is: the message ended as *Not sent* (`400 PHOTO_INVALID_DIMENSIONS`, *too big for a photo*). ChatCube now sends what Telegram's own apps send, a JPEG of at most 2560 pixels a side; a small JPEG or PNG still goes as it is. And when Telegram does not take a picture as a photo all the same, ChatCube sends it as a file by itself instead of reporting a failure - the bubble shows the picture with its name under it. An animated GIF and a very long strip go as files from the start.
- **Settings > Handling > Transfer images: an optimized copy or the original.** A new page decides what ChatCube does with a picture before it sends it: *Optimize without asking* (the default) sends a smaller copy - a JPEG of at most 2560 pixels a side, so a camera's picture of 14 MB goes as less than 1 MB - *Ask each time* shows the size of the original and of the copy and offers *Send optimized*, *Send original* and *Cancel*, and *Always send the original file* sends the file byte for byte. It holds for every network. Your own file is never changed, and a picture the copy would not make at least a tenth smaller goes as it is. To Telegram the original goes as a file, because Telegram compresses every photo again. Videos, GIFs, drawings and other files are not touched. Until now pictures always went as the original (to Telegram, since this release, as an optimized copy).
- A large picture with transparent parts, sent as an optimized copy, is white where it was see-through; it came out black.

#### 2026-12-15 *0.1.47*
- A voice message or a song that was paused goes on from where it stopped when you press Play again; it started again from the beginning.
- The icons over a message have a Download button when the message carries a picture, a video, a song or a file: it saves the file where you choose, fetching it first when it is not on this computer yet.
- The new group's form (the *Group* button) can be left without making a group: *Cancel* beside *Create group*, Escape in its fields, or the *Group* button, which reads *Chats* (with an arrow back) while the form is open. Closing it empties the form and gives the chat list its place back.
- The new group's members are ticked from the people you chat with, under *Members* in the form (five show, more scroll); the ID field under them takes anyone else. A group is on one network, so ticking someone greys out the people of the other networks.
- *Mute* / *Unmute* in a chat's menu (a right-click in the list): a muted chat plays no sound, shows no notification and does not flash the taskbar; its row shows a bell crossed out and its count in grey, and its messages are not counted on the taskbar or in the title.
- Nothing is announced during a call, a ringing one too: the count goes up quietly.
- Your profile picture shows beside your ChatCube ID at the top left, in place of the ChatCube logo; the logo stays while you have no picture.
- A click on that picture (or the logo) opens Edit profile.
- A new message that comes while you look elsewhere is announced: a short chime, a notification on the desktop (a click on it opens the chat), and the taskbar button flashes with the number of unread messages on it (Windows), on the Dock icon (macOS) and in the window title, "(3) ChatCube". Each can be switched off in *Settings > Messages > New messages*.
- On Windows a click on ChatCube's notification opens the chat even after the program that showed it has quit, or ChatCube itself: ChatCube registers as the notification's activator, and Windows starts it for the click when needed.

#### 2026-12-15 *0.1.46*
- **The relay starts again without an SMS or public-URL setting.** The
  unified settings read `CHATCUBE_RELAY_SMS` and `CHATCUBE_RELAY_PUBLIC_URL`
  with no default, and `.lower()` / `.rstrip("/")` on the missing value
  stopped the relay at start (`AttributeError: 'NoneType'`): every relay
  set up without SMS, and UltraIM's `DirectProviderTests` on Linux ("the
  relay did not come up"). An unset one now keeps its default, as
  `CHATCUBE_RELAY_SMTP_SECURITY` does.

#### 2026-12-14 *0.1.45*
- **Switching chats is instant.** Opening a chat took two to three seconds
  on Telegram, the chat blank meanwhile. ChatCube now keeps the messages of
  the last 40 chats opened, and fetches the newest 8 chats of the list in
  the background once it is there, so those open with their messages at
  once; what is new is fetched behind them and joins without a jump. A chat
  not kept shows its newest 40 messages first and the rest of its history
  after them. A message that arrives in a kept chat is added to it while it
  is closed.
- **Telegram reads its own database first.** A chat's history comes from
  what TDLib holds on the computer (milliseconds) before the network is
  asked for the rest: it used to wait on up to ten round trips.
- **Kept chats survive a restart.** The kept messages are saved to disk,
  encrypted (XChaCha20-Poly1305 with a random key readable by your account
  only), ten seconds after a change and when ChatCube closes, and read again
  at the start: chats open at once from the first click. Nothing is saved
  while ChatCube signs in with a password or an UltraAuthenticator code, and
  a file saved before such a choice is deleted. Signing out of a messenger
  deletes its kept chats too.
- **A tool bar over the message under the pointer.** Hovering a bubble shows
  four small icons over its top right corner, as UltraFiler shows them over
  a file: *Reply*, *Edit*, *Copy text* and *Delete*. A button the message
  does not allow (Edit on someone else's message, Copy on a picture without
  words) is greyed, and its tooltip says so. Copy answers with a check mark
  that flashes on its button; Delete asks *for me* or *for everyone* in a
  small menu when both can be done. The right-click menu stays as it was.
- **Telegram's animated emoji and stickers play.** An emoji sent alone,
  which Telegram plays as an animation, showed as "[AnimatedEmoji - not
  shown in ChatCube yet]". It now plays in its bubble, looping, as do
  Telegram's animated stickers (Lottie, .tgs), drawn by rlottie. The chat
  repaints only while one is in sight. A ChatCube built without rlottie
  shows the sticker's still picture instead, or the emoji itself, large.
- **Animated stickers play on Windows and macOS too.** MSYS2 and Homebrew
  have no rlottie, so those builds showed the still picture. ChatCube now
  builds the copy of rlottie bundled in `UltraCanvas/third_party/rlottie`
  wherever the system has none; Linux keeps using `librlottie-dev`.
- **Video stickers show their picture.** A Telegram sticker that is a video
  (.webm) showed an empty box once its file had come; it shows its preview
  picture, or its emoji.
- **The date tooltip no longer covers the tool bar.** A message's tooltip
  (its date, and how far our message got) opens under the bubble, and only
  while the pointer is on the bubble.
- **A message that was not sent says why.** It said only "A message could
  not be sent." Now the network's own answer travels with it — Telegram's
  error code and words (such as `400 PHOTO_INVALID_DIMENSIONS`), Matrix's
  HTTP status and `errcode` — and shows in the status line and in the
  message's tooltip. A click on the bubble, or *Why was it not sent?* in its
  right-click menu, opens a report: the network, the chat, what was sent
  (its file, size, type and pixel size, and whether the file is still
  there), when, the reason, and for the usual refusals what it most likely
  means. *Copy report* puts it on the clipboard for a bug report.

#### 2026-12-13 *0.1.44*
- **Settings > Display > Mouse pointer magnification glass.** The
  screenshot button's area picker shows a glass in a corner of the screen
  with the pixels around the pointer enlarged; it was fixed at four times
  and 180 pixels. The new page sets whether it shows, how much it enlarges
  (2x to 6x) and how large it is, and *Restore defaults* brings the three
  back. The settings window is 100 pixels wider, for the page's name in the
  tree. In all 31 languages.
- **The settings' overview names the glass.** Its line for *Display* said
  only where the feature icons are; it now also names the magnification
  glass for a screenshot's area.

#### 2026-12-12 *0.1.43*
- **One "Add messenger" button.** The five rows of network buttons in the
  sidebar (Matrix, Telegram, Mastodon, Mattermost, Zulip, Signal, XMPP, IRC)
  are one button beside *Group*. Its menu lists, with logo and name, the
  messengers that are not connected yet; with all of them connected the
  button goes. The chat list starts four rows higher.
- **A messenger signs in in a window of its own.** The form of the messenger
  chosen in the menu opens as a small window over ChatCube, not inside the
  sidebar: its fields, its QR code, and under them what the network says
  while you wait. It closes by itself once you are signed in; Escape or its
  close button puts it away before. It never opens by itself: a session that
  ended elsewhere says so in the status line, and the messenger is back in
  the menu.
- **Telegram: the QR code stayed on screen after the phone had confirmed
  it.** The status line already said *Telegram: signed in* while the sidebar
  still showed the code to scan, and the button that would have closed the
  form did nothing once Telegram was connected. Telegram answers a scanned
  code with the connection alone, which ChatCube did not take as the end of
  the sign-in; it does now, and the window closes.
- **A connected messenger has a row above the chat list.** Its logo and name,
  and how many messages are new in how many of its chats (*3 new messages ·
  2 chats*, *No new messages* otherwise). While one of those messages is less
  than half an hour old the figures blink. The arrow at the end of the row
  opens its menu: *Open the newest unread chat*, *Sign out*, and for Matrix
  *Export keys* / *Import keys* (they were buttons in the Matrix form).
- **One list, and switches to narrow it.** The chats of every messenger are
  in the one list. A row's logo and name are a switch: on, the list shows
  that messenger's chats only - with those of the other switches that are
  on - and with none on it shows every chat again. ChatCube's own chats have
  a row, and so a switch, as soon as another messenger is connected. A
  messenger the list leaves out still counts and blinks in its row, and a
  chat of it opened from elsewhere (its newest unread chat, a member's menu,
  a contact just added) switches it on.
- `tools/screenshot.sh` clicks where the shorter sidebar has its rows now,
  and writes `add-messenger.png` and `account-window.png`.

#### 2026-12-12 *0.1.42*
- **Android: ChatCube could not reach its relay.** The connect screen showed
  "SSL peer certificate or SSH remote key was not OK", whatever the relay's
  certificate. UltraNet's libcurl had no trust roots on Android; it now reads
  the platform's own roots (framework changelog). On every platform the
  connect screen now shows libcurl's specific reason for a certificate
  failure, not only the error class.

#### 2026-12-06 *0.1.41*
- **A chat scrolled up stays where it is.** Reading older messages, a
  message that comes in - or one you send - no longer pulls the chat down
  to the end. While the chat is scrolled up, a round *Down* button sits over
  the bottom right corner of the messages and takes you back to the newest
  one; when messages arrived below meanwhile it blinks, and its tooltip says
  how many. Messages that arrive while you are scrolled up stay unread - in
  the conversation list too - until you scroll down to them or press the
  button. Scrolled back down by hand, the chat follows new messages again
  and the button goes. At the end, a message whose picture turns out taller
  than first guessed is still shown to its foot.
  The button's two texts are drafted in every language (machine drafts,
  reviewed by -).

#### 2026-12-05 *0.1.40*
- **The app icon is all vector.** The camera and the speech bubble on the
  cube's sides were small pictures inside `media/appicon/ChatCube.svg` and
  went soft at large sizes; they are now the original vector drawings, laid
  onto the cube's faces where the pictures were, so the icon stays sharp at
  any size. `ChatCube.png` is rendered again from it.

#### 2026-12-02 *0.1.39*
- **A new app icon.** ChatCube's icon is now a cube with a speech bubble, a
  camera and message lines on its faces (`media/appicon/ChatCube.svg`, with
  `ChatCube.png` rendered from it at 256 pixels). The window, the taskbar,
  the about and settings logos, the Windows `.exe` and the Android launcher
  all take it from there.

#### 2026-11-26 *0.1.38*
- **Start ChatCube with the computer.** *Settings > General > Startup* has
  two choices: *Manually* (when you open it) and *When the computer starts*,
  which adds ChatCube to the computer's own list of programs that start as
  you sign in - minimized (`--minimized`), so messages and calls arrive from
  then on and the window waits. The choice is read from that list each time
  the page is shown, so switching ChatCube off in the Task Manager's Startup
  tab, macOS Login Items or the desktop's autostart settings shows as
  *Manually* here. Where ChatCube cannot add itself (a Flatpak, a Snap, an
  MSIX package) the page says so.

#### 2026-11-26 *0.1.37*
- **The newer texts in every language.** Entries added since the
  catalogue was last translated showed in English; all 29 languages now
  have them (machine drafts, reviewed by -).

#### 2026-11-25 *0.1.36*
- **Your profile picture, end to end to your contacts.** Edit profile has a
  picture at its head: *Choose a picture* opens one, a crop window places it
  in the circle (drag it, zoom with the slider or the wheel, see it at the
  sizes your contacts will), and *Save profile* sends it to every contact
  as ChatCube Direct sends a message - sealed, over the direct link or
  through the relay's queue, which never holds it in the clear. A contact
  you add later gets it when you become contacts; *Remove* takes it away at
  theirs too. The picture is made small enough on the way (256 pixels, at
  most 32 KB). Your contacts' pictures show in the chat list, at the head of
  the chat and beside their messages in a group, instead of their initials.
  Built on the framework's new profile picture element; an older ChatCube
  simply does not show the picture.
- `chatcube-peer --picture <file>` sets the command-line identity's picture
  (`""` removes it), for trying the above without a second computer.
- **Faces from Matrix and Mastodon too.** Your Matrix and Mastodon
  contacts' profile pictures - and a Matrix room's own picture - now show in
  the chat list, at the head of the chat and beside their messages, as
  Telegram's already did. Someone on Mastodon without a picture keeps their
  initials rather than the grey silhouette.

#### 2026-11-24 *0.1.35*
- **A settings switch's label wraps instead of being cut off.** The switches
  were one line in a fixed 460 px, which the Greek "On this network" switch
  filled to within a few pixels; a longer translation, or a wider font on
  another system, now goes onto a second line.

#### 2026-11-23 *0.1.34*
- **The message field starts one row high and grows with the text.** It
  was two rows high whatever it held. Now it is one row while the message
  is one line, and grows by a row for each line the words wrap or break
  into, up to four rows; a longer message scrolls inside the field with
  its scrollbar. It shrinks again as text is deleted, and back to one row
  when the message is sent.
- **A + beside the message field, and you choose which icons are where.**
  The features of the message field - a picture, video or file, smileys &
  stickers, a screenshot, a location, a voice and a video message - are
  either in the field's row or behind a new **+** at its left, which opens
  a menu of them. *Settings > Display > Feature icons* sets each one to
  *In the message field*, *Behind the + button* or *Not shown*; the change
  shows at once. Out of the box the paperclip, the smileys and the voice
  message are in the field; the screenshot (which moved behind the +), the
  location and the video message are behind the +.
- **Smileys and stickers.** The smiley button opens a grid of emoji; a
  click puts one into the message at the caret, and the grid stays open
  for more. The small arrow beside it lists the sets, each shown by one
  example - Smileys, Hands, Hearts, Animals, Food & drink, Celebrations &
  things - and *Cubes*, an example sticker set drawn for ChatCube. A
  sticker goes with the message as a picture. The button opens the set
  chosen last.
- **A location from OpenStreetMap, shown as a map.** Location opens a
  window with a map: search a place by its name or address, click the map
  to put the pin there, or press *My position* to put it where this
  computer is (it asks the system's location service - macOS and Windows
  ask you once whether ChatCube may). The wheel or + and - zoom, a drag
  moves the map. Insert writes the place and its openstreetmap.org link
  into the message. In the chat a location shows as a card - the map with
  its pin and the place's name - and a click on it opens the place on
  openstreetmap.org; other programs show the name and the link.
- **A screenshot straight into the message.** A new button beside the
  paperclip hides ChatCube, shows the screen frozen and dimmed, and takes
  the window you click or the area you drag (Enter takes the whole screen,
  Escape gives up). The picture then waits above the message field like a
  pasted one, with its x to drop it, and goes with the next message.
  ChatCube comes back either way. The button is there on Linux, Windows and
  macOS (where macOS asks once for the Screen Recording permission), not on
  Android.
- **The search and its kinds in one row.** The row of buttons under the
  search field (All, Pictures, Videos, Audio, Files, Links) moved into the
  search row as one segmented control: *All* in words, the rest as icons
  that name themselves when the pointer rests on them. The chat gets that
  row's height back; the field is a little narrower.

#### 2026-11-21 *0.1.33*
- **ChatCube for Android.** ChatCube now builds as an Android app,
  `ChatCube-<abi>.apk` (arm64-v8a for phones, x86_64 for the emulator),
  from the same code as the desktop's: ChatCube Direct, Matrix (without
  end-to-end encryption for now), Mastodon, Mattermost, Zulip, XMPP and IRC
  are built into it. Telegram and Signal are not - Telegram's TDLib and
  signal-cli do not run on Android - and their buttons are not shown. The
  microphone and the camera are asked for the first time a voice or video
  message is recorded or a call made or answered. Video calls are sound
  only on Android for now. How to build and install it:
  `Apps/ChatCube/android/README.md`. The APK has not been run on a phone yet.
- **A narrow window shows one column at a time.** Below 640 pixels wide -
  a phone, or a desktop window made narrow - the chat list fills the
  window; opening a chat shows it in the list's place, with a back arrow
  before its name (on Android the back key does the same). A chat that is
  not on screen is not marked read when a message arrives in it.
- **The sidebar shows only the networks ChatCube can reach.** A network
  whose module is missing from this installation no longer has a button
  that fails when pressed.
- **A message longer than one line is shown whole.** A message that wrapped
  in its bubble showed only its first line, ending in "…", although the
  bubble had room for the rest. On a phone that was nearly every message.

#### 2026-11-20 *0.1.32*
- **ChatCube Direct, Mattermost and XMPP over WebSocket connect on macOS 14
  and 15.** Their connections are WebSockets, and on those systems there
  was none to be had: the WebSocket client was libcurl's, and Apple's own
  libcurl lists no WebSockets through macOS 15. Mattermost signed in and
  then received nothing, XMPP's WebSocket binding failed its sign-in, and
  ChatCube Direct - whose relay connection is a WebSocket - could not reach
  its relay. UltraNet now brings a WebSocket client of its own for such a
  system, on the Mac's own TLS and certificates; nothing changes where
  libcurl has WebSockets.

#### 2026-11-19 *0.1.31*
- **With "Use system proxy settings", every network takes the same way
  out.** When the system names a web proxy and no SOCKS proxy, Telegram and
  Signal went through it but IRC and XMPP connected directly past it. IRC
  and XMPP now go through it too. If that proxy does not let a chat server
  through (some allow only web addresses), signing in says so and names
  the proxy: add the server under *No proxy for* to reach it directly.
  Framework changelog: UltraNet_ResolveTunnelProxy.
- **Signal says why it stopped.** If signal-cli ended and could not be
  started again - Java removed, for instance - the Signal status stayed at
  "reconnecting" without a reason. It now shows what signal-cli said, and
  comes back by itself once it can be started. Framework changelog: UltraIM
  Signal, a daemon that cannot be started again says why.
- **Signal goes through the proxy.** Signal, like Telegram, connected
  directly whatever Settings > Networks > Proxy said. ChatCube now starts
  signal-cli for the proxy chosen there (HTTP or SOCKS) and starts it again
  when you change the setting - you stay linked, no new QR code. signal-cli
  cannot use a proxy that asks for a user name and password, and ChatCube
  can hand a proxy only to signal-cli's Java version, 0.13.13 or later -
  not to its native build or an older one: in those cases it says so on
  the Signal status line instead of connecting directly. If you run the
  signal-cli daemon yourself, its proxy is yours to set. Framework
  changelog: UltraIM Signal, the proxy setting reaches signal-cli.
- **Telegram goes through the proxy.** With a proxy chosen under Settings >
  Networks > Proxy - or set in the system - ChatCube reached its relay and
  Matrix through it, but Telegram still connected directly, so where
  Telegram needs a proxy its messages were not delivered. Telegram now
  uses the same proxy (SOCKS or HTTP, with its user name and password), from
  its first connection on, and follows a change of the setting within a few
  seconds without signing in again. Framework changelog: UltraIM Telegram,
  the proxy setting reaches TDLib.

#### 2026-11-18 *0.1.30*
- **Only the networks you use are loaded.** ChatCube used to load every
  network's module at start - Telegram, Matrix, Signal and the rest - even
  for an account on ChatCube alone, each starting its own worker. Now it
  loads ChatCube Direct and the networks you are signed in to; another
  network's module is loaded when you press its button, and one you sign
  out of is not loaded at the next start. The first start after the update
  still finds every network you were signed in to.
- **Who is typing, and where.** Someone typing now shows in the chat list
  too - in the accent colour, in place of the last message - so it is seen
  in a chat that is not open. In a group it says who: "Anna is typing…",
  "Anna and Ben are typing…", "Anna and others are typing…". And Mattermost
  and Zulip now show typing both ways, as the other networks did.

#### 2026-11-17 *0.1.29*
- **A group's new name no longer flips back for a moment.** Renaming a group
  right after it was made could show its first name again until the next
  change arrived: the relay's notice of the group being made could reach
  ChatCube after the answer to the rename. With ChatCube relay 1.6.0 every
  change to a group is numbered, and ChatCube ignores a notice older than
  what it already shows - which also keeps a group you left from coming
  back. With an older relay ChatCube works as before. Framework changelog:
  ChatCube relay 1.6.0, group revisions.
- **Mattermost and Zulip.** Two team chats join ChatCube, with buttons in a
  third row: your server, your user name or e-mail and your password (and,
  for a Mattermost account with two-factor sign-in, the code from your
  authenticator app). Mattermost brings your direct and group messages and
  your teams' channels, with thread replies; Zulip your direct and group
  messages and each topic of your streams as a chat. Texts, files of any
  kind with the progress bar, edits, deletes, read marks, search; the next
  start signs in by itself. The status line shows the account's name.
- **Which network?** An address more than one signed-in network takes
  (`@user`: Telegram and Mattermost; an e-mail: Zulip and Mattermost) asks
  which one when added; when none of them is signed in, the status line
  names them.
- **Signal.** A Signal button shows a QR code to scan with the Signal app on
  the phone: ChatCube becomes a linked device (through signal-cli, which is
  installed separately). Chats and groups, replies, edits, deletes, ticks,
  typing, pictures and files; numbers and Signal usernames in *Add*.
- **XMPP.** Any XMPP (Jabber) server, over TLS (port 5222 or 5223, found from
  your address) or WebSocket: your address and
  password, your contacts and rooms, the server's history, ticks, typing,
  edits, deletes, replies and file uploads. The password is not kept, only
  keys derived from it.
- **IRC.** Server, nickname and (for a registered one) password; `#channel`
  joins, a nickname opens a private chat, the network's own chat shows its
  notices and takes commands. Over TLS unless the server starts with
  `irc://`. A nickname in use is changed and the status line says to what.

#### 2026-11-16 *0.1.28*
- **Mastodon.** A Mastodon button beside Telegram signs in to any Mastodon
  server (or one that speaks its language: GoToSocial, Akkoma, Pleroma) on
  the server's own page in the browser - type the server, press *Sign in in
  the browser*, allow ChatCube there. Your direct messages join the list:
  one chat per set of people, texts, replies, edits, deletes, pictures,
  videos and sound, with the upload's progress bar. `@user@server` in *Add*
  or *New group* starts a chat there. The next start signs in by itself.
- **Public groups.** A group's owner can make it public (*Make public* in
  its right-click menu; *Make private* takes it off the list again). Everyone
  signed in to ChatCube then sees it under **Public groups** in the sidebar,
  with its number of members and a *Join* button - no invitation needed.
  Messages stay end-to-end encrypted, each sealed for every member, so a
  public group holds up to 256 people. Someone its owner takes out cannot
  join again by themselves. Needs ChatCube relay 1.5.0.
- **A group editor.** *Group settings…* in a group's menu: its name, a
  **description** (shown when the group's name is hovered, and in *Public
  groups*), public or private, and the members - **Message**, and for the
  owner **Remove** and **Block** - with the blocked ones listed to
  **Unblock**. *Block* is also in a member's menu. Removing someone no
  longer keeps them out of a public group; blocking does.
- **The network buttons in two rows** (Group, Matrix / Telegram, Mastodon),
  so every name fits.

#### 2026-11-16 *0.1.27*
- **Sending no longer holds up the window.** The message field is free the
  moment you press send; reading a big file, making a video's preview
  picture and handing it to the network happen in the background, in the
  order things were sent.
- **A file on its way shows how far it is.** A bar under the bubble with
  *Sending 42 %* or *Receiving 42 %*, on ChatCube Direct, Telegram and
  Matrix, gone once the file is all there.
- **Videos show their picture.** Your own video shows its preview picture,
  size and length as soon as you send it; a video that arrives without one
  (its sender's ChatCube made none) gets one made here from the file. Where
  ChatCube is built without VideoFX the picture comes from the video
  player's own frame grab.
- **Songs are audio.** An MP3, OGG, M4A, FLAC or WAV file shows a note and a
  play mark and plays in its bubble (a click again pauses), as a voice
  message does.
- **Videos play in the chat.** A click on a video plays it in a player over
  the message field, with its own controls and a ×; *Open* in its menu
  still opens it full size.
- **Filter the chat.** Under the search field: *All*, *Pictures*, *Videos*,
  *Audio*, *Files*, *Links* - the list shows only that kind (with the words,
  when some are typed); songs sent as files count as audio, not as files.
- **A long file name stays inside its bubble.** The name is bold, and the
  bubble is now measured that way too.

#### 2026-11-15 *0.1.26*
- **Reply to a message.** A message's right-click menu has **Reply**: a bar
  over the message field says whom you answer and what, with a × (or
  Escape) to give it up; the reply shows the message it answers at the top
  of its bubble - the name in their colour, the first words under it. On
  ChatCube Direct, Matrix and Telegram.
- **Edit a message.** A double click on one of your own messages, or
  **Edit** in its menu, puts its words in the field with an *Edit message*
  bar over it; Enter keeps the change, Escape gives it up. The bubble says
  *edited* beside the time, on both sides. ChatCube Direct (new: the
  change travels to the other side as the message did), Matrix and Telegram.
- **Search in a chat.** A field over the messages searches the chat's whole
  history as you type: the list shows only what matches, with how many were
  found; the × shows the whole chat again.
- **Voice messages.** The microphone beside the field records; a bar shows
  how long, with a × to throw it away and send to send it. A voice message
  shows as a play mark and its length, and plays in its bubble (a click
  again pauses). On Matrix and Telegram it is their own voice message too,
  with a play button in their apps.
- **Video messages.** The camera button opens the camera over the field: its
  red button records and stops, **Send** sends the video with its length,
  **Cancel** throws it away.
- **Copy text** in a message's menu.
- **Sent, delivered, read - easier to tell apart.** The ticks beside the
  time are a little smaller and a read message's ✓✓ are blue instead of the
  bubble's green, so read stands out from sent (✓) and delivered (✓✓,
  grey); a message that could not go says *Not sent*. Hovering over one of
  your messages says it in words: *Sent - not on their device yet*,
  *Delivered - on their device, not read yet*, *Read*.

#### 2026-11-15 *0.1.25*
- **The person you add sees your chat at once.** Adding someone by their
  ChatCube ID now tells them: your chat appears in their list straight away
  (while they are online; otherwise at their next sign-in), not only when you
  send the first message. Through a relay this needs ChatCube relay 1.4.0
  (`contact.added`, and the adder put in the other person's contacts); on the
  local network without one, the ChatCube nearby is told over the connection.
- **Drop files on ChatCube.** Files dragged from a file manager onto a chat in
  the list open that chat and wait in its strip above the message field;
  dropped on the open chat - its messages, the field - they wait there too,
  each with its × as with the paperclip. A folder is not sent.
- **The paperclip shows every file.** Its dialog opens on *All files* instead
  of pictures and videos only; *Pictures and videos* is still there to pick.

#### 2026-11-14 *0.1.24*
- **The look changes while ChatCube is open.** Choosing System, Light or
  Dark on the Settings window's Look page shows at once, in every ChatCube
  window - the main window, Settings and Edit profile - instead of at the
  next start; under System, ChatCube turns dark or light with the computer
  (its own mode, or the Look page of UOS-Settings) as it changes.
- **Dark look, everywhere**: the scroll bars of the conversation list, the
  messages, the Settings tree and the Edit profile page, the menus, the
  confirm and rename dialogs and the shared Proxy page take ChatCube's dark
  colours instead of light defaults.
- **Initials that read on every avatar**: the avatar colours of the light
  look are a shade deeper, so the white initials (and a sender's name in a
  group) stand out at 4.5:1; in the dark look the initials are dark on the
  lighter avatar colours. The Hang up button's words, too, read on its red in
  both looks.

#### 2026-11-13 *0.1.23*
- **ChatCube speaks 30 more languages.** Every text it shows is translated
  into Arabic, Catalan, Chinese (simplified and traditional), Czech,
  Danish, Dutch, Finnish, French, German, Greek, Hebrew, Hindi, Hungarian,
  Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese
  (Portugal and Brazil), Romanian, Russian, Spanish, Swedish, Thai,
  Turkish, Ukrainian and Vietnamese - `media/locale/<lang>/ChatCube.json`,
  367 texts each, in the terms each language's standard catalogue
  already uses. They are machine drafts (`@translated-by: machine draft
  2026-11-13, reviewed by -`) until a speaker of the language reviews them.

#### 2026-11-13 *0.1.22*
- **Escape closes the chat list's menus, and the next click works**, also with
  the pointer over a submenu on a desktop where the focus follows the pointer
  (UltraCanvas: a popup's own window hands its keys on).
- **Telegram supergroups show their members** in the chat list's menu: the
  most recently active, by name, the creator marked owner, and "Members
  (5,240)" with "and 5,200 more" for the rest - also under the group's name.
- **Renaming a ChatCube group on an older relay says why it cannot be done**:
  "This relay cannot rename groups yet - it needs ChatCube relay 1.3.0 or
  later". The relay's README says how its operator updates it.

#### 2026-11-13 *0.1.21*
- **A right-click on a chat in the list opens its menu** - without opening
  the chat. For every chat: *Open*, *Mark as read* / *Mark as unread* (a dot
  where the count would be, until you open it), *Pin to top* / *Unpin*
  (pinned chats stay above the rest, with a pin). For a person: *Voice call*
  and *Video call* where the network can call them, *Copy ChatCube ID* (or
  *Copy address* on Matrix and Telegram), *Add to group* with the groups of
  that network they are not in yet, and *Delete chat*, which deletes the chat
  and its messages on this computer only - they keep theirs, and a new
  message from them starts it again. For a group: *Members*, each with a menu
  of their own (*Send a message*, *Copy ID*, and - for the group's owner -
  *Remove from group*), *Add members*, *Rename group* and *Leave group*.
  Members are shown by name; a big group lists its first 40 and says how
  many more. ChatCube, Matrix and Telegram groups have all of it, as far as
  the network lets the account (in most Telegram groups renaming and taking
  people out is for administrators). Pins and unread marks are kept with
  the settings. Renaming a ChatCube group needs ChatCube relay 1.3.0.
- **"1 member", not "1 members"**, under a group's name.

#### 2026-11-12 *0.1.20*
- **Every text ChatCube shows goes through UltraLocalisation (`Tr`)**, so
  ChatCube can be translated: the sign-in, recovery and Connecting pages,
  the sidebar, the conversation pane, calls, the status line, the Edit
  profile window and every Settings page. The English catalogue,
  `media/locale/en/ChatCube.json`, now holds all 329 texts. Sentences with
  a name or a number in them are whole texts with placeholders, so a
  translation can put them in its own order.
  - In English, "1 member", "1 byte" and "1 room key imported" are now
    singular.

#### 2026-11-12 *0.1.19*
- **The relay is a setting, not a field on the sign-in page.** ChatCube
  Direct signs in through `https://relay-chatcube.ultraos.eu` unless it is
  changed in the new *Settings > Networks > Relay* page (*Restore defaults*
  brings ULTRA OS's relay back). Making an ID and recovering one use it too.
- **Connecting has a page of its own.** At every start with an ID on the
  computer, and after *Create my ChatCube ID* or *Unlock*, ChatCube shows
  *Connecting…* with the relay's address instead of the create-account
  form. When an ID cannot connect, the page says why and offers *Try again*
  and *Settings*; a password or code to type goes back to the form.

#### 2026-11-11 *0.1.18*
- **Settings > Appearance > Look: *System*.** Beside *Light* and *Dark*, the
  computer's own look - its light or dark mode, and the Look page of
  UOS-Settings over it - is the default. The theme is set under the
  application's `Own` policy with `ThemeFor` as the provider; the look is
  still decided when ChatCube starts, and the fonts are the desktop's.

#### 2026-11-11 *0.1.17*
- **A right click on a message opens a menu.**
  - **Open** and **Save as** for a picture, a video or a file, received or
    sent: *Save as* puts a copy where you choose, fetching the file first
    when it is not on this computer yet.
  - **Delete for me** removes the message from your side only.
  - **Delete for everyone** removes it from the other side too, and asks
    first because it cannot be undone.
  - The menu shows what the chat's messenger allows for that message. In a
    ChatCube chat: a text you sent can be deleted for everyone until the
    other person has read it, afterwards only for yourself; a picture, a
    video or a file you sent at any time; in a group, any message of yours
    at any time. A file deleted for everyone is also removed from the other
    person's ChatCube. Matrix offers *for everyone* only, Telegram both.
  - Needs the framework's UltraIM delete scope (its changelog:
    `ultraim-delete-scope`).

#### 2026-11-11 *0.1.16*
- **Settings > Networks > Proxy.** Matrix and the ChatCube relay are reached
  through the proxy every ULTRA OS application shares, and the page opens
  the Proxy settings dialog to choose it.

#### 2026-11-04 *0.1.15*
- **Your e-mail address is confirmed by a link.** Right after you make your
  ChatCube ID, the relay e-mails a link to the address you gave; opening it
  shows a page that says the address is confirmed. Edit profile shows
  whether it is, with *Check* and *Send again* under the field. The phone
  number is confirmed by a code sent by SMS, when the relay can send one.
- **Your ChatCube ID can come back on a new computer.** With the address
  confirmed, *Turn recovery on* in Edit profile lets the relay keep a copy of
  your key. On another computer, *Recover my ChatCube ID* under the sign-in
  card asks for the relay and your e-mail address; the relay e-mails a link
  there - only if an ID really has that address. Open it and confirm on the
  page, and ChatCube, which has been waiting, signs in as you by itself -
  same ID, same contacts - and you get an e-mail saying so. Recovery is off
  until you turn it on, and the window says why: whoever runs the relay can
  read that copy, and whoever reads your e-mail can recover your ID. The
  relay needs an e-mail sender for it (ChatCube relay 1.2.0); one without
  says so.

#### 2026-11-02 *0.1.14*
- **An e-mail address and a phone number for every ChatCube ID.** A new ID
  asks for both: they are how the account is recovered, kept in the
  identity's encrypted key vault on this computer and on the relay, for the
  owner alone - contacts see the name, never these.
- **A password, an UltraAuthenticator code, or both to sign in.** The
  sign-in card asks how signing in on this computer is protected: no
  password (as before), a password - the key to the ID is then encrypted
  with it (Argon2id, XChaCha20-Poly1305) and cannot be read without it - a
  6-digit code from UltraAuthenticator or any other authenticator app, or
  the password and the code. A protected ID asks for them at every start,
  the password first, then the code; each code works once, and after five
  wrong ones ChatCube waits before it takes another.
- **Edit profile.** The person button beside your ID opens a window with
  the name, the e-mail address and the phone number, and how signing in is
  protected. Changing the protection asks for what protects it now; a new
  authenticator is a QR code (and its key, for typing) that
  UltraAuthenticator scans from the screen, proven with the first code it
  shows.

#### 2026-11-01 *0.1.13*
- **A Settings window.** The gear beside the copy button, at the top of the
  sidebar, opens it - laid out as UltraFiler's: the sections on the left,
  each with its pages, the chosen page on the right with what it is about
  at its foot, and *Restore defaults* and *Close* in the bar below. Every
  change applies at once and is saved
  (`<settings folder>/ChatCube/settings.json`).
  - *Appearance > Look*: light or dark, from the next start (`--dark`
    still wins).
  - *Appearance > Time & date*: a 24- or 12-hour clock (`14:05` or
    `2:05 PM`), and the date as `31.10.2026`, `2026-10-31` or `10/31/2026`,
    in the open conversation too.
  - *Messages > Sending*: Enter sends, or Ctrl+Enter sends and Enter starts
    a new line - for long messages of several paragraphs.
  - *Messages > Typing*: whether the other side is told you are typing,
    and whether you see when they are.
  - *Networks > Accounts*: where ChatCube Direct, Matrix and Telegram each
    stand, your ChatCube ID to copy, and signing out of Matrix or Telegram
    (their conversations leave the list).
  - *Networks > Local network*: whether the people found on this network
    are listed in the sidebar.
  - *Extras > Data folder*: where your identity, contacts and history are
    kept, to open or copy; *Extras > About*.
- **The Matrix and Telegram buttons keep their names.** Signed in, they
  read "Matrix: @you:matrix.org" and "Telegram: signed in", and signed out
  "Matrix account" / "Telegram account" - all longer than the third of the
  sidebar each has. They now always say *Matrix* and *Telegram*; where the
  account stands is their tooltip.

#### 2026-11-01 *0.1.12*
- **`ChatCube --minimized`** starts with the window minimized, so messages
  arrive in the background - what UltraDesktop's *Start with the desktop*
  asks for.

#### 2026-10-31 *0.1.11*
- **A picture or a file waits in the composer until you send it.** The
  paperclip, or Ctrl+V with a picture or a file on the clipboard, no longer
  sends at once: what you chose or pasted sits in a strip above the message
  field - a picture as its thumbnail, a file as its name and size - each with
  a × to take it out again when it was the wrong one, and goes with Enter or
  the send button, what you typed as the caption of the first picture or
  video. A pasted picture (a screenshot, a copy from a browser or a drawing
  program) is kept as a file in ChatCube's cache and deleted when dropped.
- **An SVG drawing shows as a picture.** Sent or received as a file - the
  networks take no SVG as a photo - it is drawn in the bubble as a photo is,
  over its name and size, in the composer's strip too; and it goes with a
  preview picture so the other side sees it before the file is here.
- **The ticks show on Windows.** The `✓` and `✓✓` of a sent, delivered and
  read message were a glyph that the fonts of a Windows installation do not
  all have, and showed as a box there; they are now drawn as strokes, like
  the play mark, in every look.

#### 2026-10-29 *0.1.10*
- **Pictures, videos and files between ChatCubes.** The paperclip works in
  ChatCube Direct chats and groups too: a file goes end-to-end encrypted,
  peer to peer when both are online, through the relay's queue when not, and
  the other side sees its preview picture at once and the file as it
  finishes arriving.
- **A preview picture goes with what you send.** A photo or a video sent on
  any network carries a small preview - photos through the image pipeline,
  videos through VideoFX when ChatCube is built with it - so the other side
  sees something before the file is fetched; and a photo on its way in shows
  its preview in the bubble until it is here.

#### 2026-10-29 *0.1.9*
- **Pictures, videos and files - and people's faces.** A Telegram chat now
  shows what it holds: a photo as its picture in the bubble, a video as its
  preview picture under a play mark with its length, a file as its name and
  size, the caption under the picture. Photos and preview pictures arrive by
  themselves; a click on a video or a file fetches it and opens it in the
  media viewer (a photo opens there too, full size). The sidebar's avatars,
  the header's and, in a group, the one beside each person's bubble are their
  Telegram profile pictures when they have one, the initials as before when
  not. The paperclip in the composer sends a picture, a video or any file to
  the open chat, with the composer's text as its caption; the bubble appears
  at once and takes its ticks as a text does. The same in Matrix rooms,
  encrypted ones included; ChatCube Direct does not carry pictures yet, and
  its paperclip says so.

#### 2026-10-28 *0.1.8*
- **Sign in to Telegram with a QR code.** When Telegram says it sent the
  code to your Telegram app and the app shows none - as it has for
  third-party applications for stretches since early 2026 - *Scan a QR code
  instead* under the code field (or *Sign in with a QR code instead* at the
  start) puts a QR code in the form: scan it with the Telegram app on your
  phone (Settings, Devices, Link Desktop Device) and ChatCube is signed in
  with no code at all, after your two-step password if you have one. The
  code refreshes as Telegram renews the link; *Use my phone number instead*
  goes back to the number.

#### 2026-10-28 *0.1.7*
- **Screenshots without a display.** `Apps/ChatCube/tools/screenshot.sh`
  starts a relay and a second identity on this machine, drives ChatCube
  under Xvfb like a person would (sign in, add a contact, two messages each
  way) and writes a picture of each stage, in the light or the dark look.

#### 2026-10-27 *0.1.6*
- **A new look.** The sign-in page is a card under the ChatCube logo; the
  sidebar has round avatars with a presence dot, a soft green selection, a
  pill for adding a contact and three icon buttons (Group, Matrix, Telegram)
  in place of the full-width ones; the open conversation shows its avatar in
  the header beside round call buttons; the composer is a rounded field with
  the send button inside it; the bubbles, the date separators and the call
  bar follow the same palette. Every colour comes from one theme
  (`ui/ChatCubeTheme.*`), the ChatCube green on warm neutrals, in a light
  and a dark version: `ChatCube --dark`.

#### 2026-10-27 *0.1.5*
- **The Telegram form says where the code went.** Telegram sends the
  sign-in code as a message to the Telegram apps your number is already
  signed in on, not by SMS, and the status line's one-line hint was easy to
  miss; the form itself now says so above the code field ("Telegram sent the
  5-digit code as a message to the Telegram apps where +… is signed in -
  type it here"), and when Telegram offers another way - SMS, a call - a
  button under the field asks for it.

#### 2026-10-25 *0.1.4*
- **"Send me the code" no longer stays grey forever.** When Telegram could
  not be reached, the button went grey, nothing was said, and nothing ever
  came back. The status line now says what Telegram is doing while you wait
  (starting, waiting for the network, connecting to Telegram's servers), a
  step Telegram does not answer within 45 seconds says so and gives the
  button back, and `ChatCube --debug` (or `--log <file>`) prints what the
  networks do - the relay's answers, every object sent to and received from
  TDLib, never your number, code or password. TDLib's own log is
  `telegram/tdlib.log` in the data folder.
- **The status line keeps one entry per network.** *ChatCube: connected ·
  Matrix: signed in as @you:matrix.org · Telegram: waiting for the network…*
  sits beside what your last action said, so the relay reconnecting no
  longer wipes out what Telegram or Matrix was saying.
- **The Telegram application's API ID and hash come from your relay.** Set
  `CHATCUBE_RELAY_TELEGRAM_API_ID` / `_HASH` in the relay's `.env` and
  ChatCube takes them after it signs in to the relay; the two fields in the
  Telegram form appear only when the relay has none, or when there is no
  relay. A change on the relay reaches a Telegram session already signed in.
- **TDLib ships with ChatCube.** The build fetches `libtdjson` (TDLib
  1.8.69) into `Plugins/UltraIM/tdlib/` and the Linux and Windows packages
  carry it, so nothing has to be installed or copied by hand to use the
  Telegram account.

#### 2026-10-25 *0.1.3*
- **ChatCube crashed at start in a folder holding older UltraCanvas DLLs**
  (Windows). It now says that the `libUltraCanvas.dll` it loaded is from
  another build - with its path and both versions - and exits instead of
  crashing; keep ChatCube with the DLLs from its own package.

#### 2026-10-22 *0.1.2*
- **ChatCube from the Windows package started without its networks.** The
  package left out `Plugins/UltraIM`, so the sign-in page said "The
  ChatCube Direct module was not found" and nothing could be done. The
  provider modules (ChatCube Direct, Matrix, Telegram) ship next to
  `ChatCube.exe` now, in the zip, the installer and the MSIX, and ChatCube
  is in the Linux package too, with its modules.
- **ChatCube crashed as it quit (SIGABRT).** Closing the window ended in an
  abort inside `free()` after ChatCube had shut down: the framework's
  database layer wrote into freed memory while the messaging service closed
  its journal at exit. Fixed in UltraDatabase; ChatCube quits cleanly.
- **Signing up on a relay behind an HTTPS redirect failed with HTTP 422.**
  A relay address typed as `http://…` or without a scheme reached a server
  that redirects to `https://`, and the redirected request arrived without
  its body. ChatCube now takes a bare host as `https://`, follows the
  redirect with the request intact, and remembers the address it ended at;
  a request the relay cannot read says why instead of "HTTP 422".

#### 2026-10-21 *0.1.1*
- **Telegram.** *Telegram account* in the sidebar signs in with your phone
  number, one step at a time: the code Telegram sends, then your two-step
  password if you have one (a new number asks for your name). Your
  Telegram chats and groups join the list with replies, edits, deletions,
  typing, read ticks and unread counts; add people by `@username`, `t.me/`
  link or phone number, and start groups with them. The sign-in is kept, so
  ChatCube reconnects by itself. Not yet: secret chats, pictures and files,
  calls.

#### 2026-10-21 *0.1.0*
- **ChatCube, the ULTRA OS native messenger, rebuilt on UltraIM.** One
  window: a sign-in page that makes your ChatCube ID - a key pair on this
  computer, no account, no password - and a chat view with your
  conversations on the left and the open one on the right. Add a contact by
  the ID they give you, or start a group. Messages are end-to-end encrypted
  and travel directly between the two computers when both are online (a
  WebRTC data channel), through the relay when the other side is offline,
  and through the relay for groups. Bubbles show their delivery ticks:
  … sending, ✓ queued on the relay, ✓✓ on the other computer, green ✓✓ read.
  Typing and presence show under the name.
- **Voice calls.** *Call* rings the open contact; a bar across the top
  shows the call - *Accept* / *Decline* when it rings, *Mute* and
  *Hang up* during it, with its duration. The voice goes directly between
  the two computers (Opus over WebRTC, encrypted), and the status line says
  why a call ended: declined, busy, no answer, offline, missed.
- **Video calls.** *Video* rings the open contact with a video call. The
  other person fills the panel under the call bar, you see yourself small
  and mirrored; *Camera off* stops your picture (the other side is told and
  shows "camera off"). The picture travels directly between the two
  computers like the voice (VP8 over WebRTC, encrypted); a lost packet costs
  a moment, not a broken picture - the receiver asks for a fresh key frame.
- **Chat on your local network, with no server at all.** Leave the relay
  empty and ChatCube finds the other ChatCubes on your network by itself
  (*On this network* in the sidebar, **Add**) and talks to them directly:
  messages, read ticks, voice and video calls. Each side proves its ChatCube
  ID with its key before anything is exchanged. Next to a relay, *Also find
  people on this network* keeps the conversation going when the relay is
  out of reach. Groups still need a relay.
- **Matrix.** *Matrix account* in the sidebar signs in to any Matrix
  homeserver; your direct chats and rooms join the conversation list next to
  ChatCube Direct, with replies, edits, deletions, typing, read ticks and
  unread counts. An invitation shows in the list; answering it accepts it.
  Add someone on Matrix by their `@name:server`. The sign-in is kept, so
  ChatCube reconnects by itself. Not yet: pictures and files, calls.
- **Encrypted Matrix rooms.** ChatCube reads and writes end-to-end encrypted
  Matrix rooms like Element does (Olm and Megolm), and the direct chats and
  groups it starts are encrypted - the header says *end-to-end encrypted*.
  Each of your other devices and each of the other person's gets the keys
  from the moment ChatCube sees it; a message whose key has not arrived yet
  says so and opens when it does. *Export keys* / *Import keys* (click the
  Matrix account button once signed in) write and read the passphrase
  protected key file Element uses, to read earlier messages on a new
  device. A device whose keys change is no longer trusted.
- History that arrives late (a Matrix invitation's messages, once it is
  accepted) takes its place by time instead of coming last.
- A call the other person hangs up now always ends as a hang-up: the closing
  connection used to arrive before the hang-up message and reported the
  call as lost.
