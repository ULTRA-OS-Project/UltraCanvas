# Privacy declaration — UltraMail

**Version 1.5 (draft for legal review) · 1 January 2027**

This declaration explains what personal data the **UltraMail** application
processes, where that processing happens, which third parties it contacts and
why, and what rights you have under the General Data Protection Regulation
(GDPR). It is published at <https://ultraos.eu/ultramail-privacy/> and covers
UltraMail on Linux, Windows, macOS and ULTRA OS. It does not cover the website
itself, other ULTRA OS applications, or ULTRA OS online services such as the
UltraStore, the ULTRA OS account and the ULTRA OS Cloud.

> **Review status.** This text was drafted from the source code and
> documentation of UltraMail 0.10.119. It has no open fields, but no lawyer
> has reviewed it yet. To confirm in that review: that no data protection
> officer has to be appointed (§ 38 BDSG; if one is, section 1 names the
> contact); who hosts the sign-in service, and whether section 5.2 has to
> name that company; and the storage provider behind the ULTRA OS Cloud
> (section 5.6) before that service opens.

## 1. Who is responsible

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Germany

E-mail: [info@ultraos.eu](mailto:info@ultraos.eu)

## 2. The short version

- UltraMail is a mail program that runs **on your own computer**. Your
  accounts, passwords, messages, attachments and contacts are stored on your
  device, encrypted, and nowhere else.
- UltraMail talks to **your e-mail provider's servers** to fetch and send your
  mail. That is what a mail program is for.
- UltraMail has **no account with us**, sends us **no usage statistics, crash
  reports or telemetry**, contains **no advertising** and performs **no update
  check** that would contact our servers. ULTRA OS Development GmbH does not
  receive, store or see your mail, your contacts or your passwords. Two
  functions do use a server of ours: the browser sign-in to Gmail, Outlook or
  Yahoo passes through our sign-in service, which stores no address and no
  token (section 5.2), and a file is stored with us if you choose to put it
  into an ULTRA OS Cloud account of yours (section 5.6).
- UltraMail contacts a small number of **other servers** for specific features
  (finding your provider's server settings, signing in to Gmail, Outlook or
  Yahoo, downloading sender icons, loading pictures in HTML mail, attaching a
  cloud link, unsubscribing from a mailing list). Each is listed in section 5,
  together with the setting that turns it off where one exists.
- UltraMail is open-source software. Anyone can verify these statements
  against the source code.

## 3. What UltraMail stores on your device

All of the following is stored in UltraMail's data folder on your computer:
`~/.local/share/UltraMail/` on Linux, `~/Library/Application Support/UltraMail/`
on macOS and `%APPDATA%\UltraMail\` on Windows - or
`$XDG_DATA_HOME/UltraMail/` on any of them when that variable is set. Versions
before 0.10.52 kept the folder in `~/.local/share/UltraMail/` on macOS too;
the first start of a later version moves it, whole, to the new place.

| Data | What it is | Where |
|---|---|---|
| Account settings | Your name, e-mail address, the server names, ports and encryption settings of your provider, your signature, the sync interval | `mail.db`, encrypted (see 3.1) |
| Credentials | Your account password, app password or the OAuth2 tokens obtained when you sign in through the browser; the S/MIME certificate and private key, if you import one for signed and encrypted mail (see 5.11) | `vault/ultramail.vault`, encrypted (see 3.1) |
| Messages | The headers of the messages in your folders (the index), and the full content (text, HTML, attachments) of those UltraMail has fetched, one file per message | `mail.db`, `mail/<account>/`, encrypted (see 3.1) |
| Attachments | An attachment you open is extracted as a plain copy for the viewer; these copies are removed at every start | `cache/attachments/` |
| Outbox | Messages you have written and sent, until the server has accepted them | `outbox.db`, encrypted (see 3.1) |
| Drafts | Messages you closed without sending and chose to keep ("Save this email into the Draft folder?"), with their attachments, until you send or delete them. They are not sent to your mail server | `drafts.db`, encrypted (see 3.1) |
| Contacts | Your address book: names, e-mail addresses, phone numbers, organisations and notes you enter, plus the "needs an answer" and "written to" information derived from your own mail. UltraMail adds two kinds of contact by itself: the people you write to, and well-known services (a shop, a parcel carrier) whose mail your mail server verified. Other senders are not added. The address of a contact you delete is remembered, so that it is not added again from incoming mail | `contacts.db`, encrypted (see 3.1) |
| Sender icons | Icons of the services and websites that write to you (see 5.4) | `cache/sender-icons/` |
| Preferences | Your settings, including the addresses of the senders you trust or block, which senders may load remote pictures and which websites you trust | `preferences.ini` |
| Personal dictionary | The words you add with *Add to Dictionary* while writing. The spelling is checked on your computer, by the checker of Windows or macOS or with the dictionaries installed on Linux; UltraMail sends no text away for it. The file is shared with the other UltraCanvas applications | `UltraCanvas/UserDictionary.txt`, beside the UltraMail folder |
| Replacement list | The abbreviations you enter yourself and the text that replaces them as you type ("mfg" → "Mit freundlichen Grüßen"), saved unencrypted. The file is shared with the other UltraCanvas applications | `UltraCanvas/ReplacementList.txt`, beside the UltraMail folder |
| Cloud storage accounts | The cloud storage accounts you add for "Attach cloud link" (see 5.6) | `cloud.db`, encrypted (see 3.1) |
| OAuth client registration | If you register your own OAuth client with Google, Microsoft or Yahoo, or name another sign-in service: its client id and secret, the service's address | `oauth.ini` |
| Timing trace | A log of what UltraMail is doing and how long each step takes, for performance diagnosis. It names accounts and folders and timings, not message contents. It is emptied at every start and never leaves your device. `ULTRAMAIL_TRACE=0` turns it off | `trace.log` |
| Last connection | The time UltraMail last reached a mail server | `last-connected` |
| Crash dump (Windows only) | If UltraMail crashes, Windows' memory image of the program at that moment, for diagnosis. It can contain parts of the messages that were open. It stays on your device unless you send it to someone yourself | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

What the table does not call encrypted is a plain file that your user account
on the computer can read.

UltraMail keeps no OpenPGP keys of its own: for OpenPGP it uses the keys in
the GnuPG keyring on your computer (see 5.11).

### 3.1 How credentials and stored mail are protected

Passwords and sign-in tokens are never written into the account settings.
They are kept in an encrypted vault file (key derived with Argon2id, content
encrypted with XChaCha20-Poly1305). The vault is unlocked in one of two ways:

- by a **device key** file next to it, which only your user account on the
  computer can read (the default; UltraMail then starts without asking); or
- by a **Primary Password** you choose in *Settings → Privacy → Primary
  Password*. It is never stored, the device key is removed, and UltraMail
  asks for the password at every start before it reads anything. If you
  forget it, no one, including us, can recover what the vault holds; you set
  the accounts up again.

The stored mail is encrypted too. The mailbox index, the address book, the
outbox and the cloud accounts are encrypted database files, and every
downloaded message is a file encrypted as a whole (XChaCha20-Poly1305), under
a random storage key that is kept in the vault. These files show nothing when
they are opened with another program or copied on their own. With the device
key, whoever can read your whole data folder (the files and the key) can read
the mail; with a Primary Password, nothing on the computer opens them without
it. A data folder written by a version before 0.10.78 is converted at the
first start of a later one.

### 3.2 Who can read this data

Only you, and anyone who has access to your user account on the computer or to
a backup of the whole data folder; with a Primary Password, only someone who
also knows it. UltraMail does not upload, synchronise or copy the data folder
anywhere.

Deleting an account in UltraMail deletes everything it keeps for that account
on your computer: its messages, its drafts and the messages waiting in its
outbox, its settings, and its credentials - the password, the sign-in tokens
and the S/MIME certificate with its private key. Anything that cannot be
deleted at that moment, because the vault is locked or mail is being fetched,
is deleted the next time UltraMail starts or the vault is opened. The address
book is shared by all your accounts and stays. Mail on your provider's server
is not affected. Deleting the data folder removes everything UltraMail knows.

### 3.3 Our role

Because this processing happens on your device, under your control and for
your own purposes, ULTRA OS Development GmbH is **not the controller** of this
data within the meaning of Art. 4(7) GDPR. We describe it here for
transparency, and because the platforms and stores through which UltraMail is
distributed require a privacy declaration.

## 4. Data UltraMail sends to your e-mail provider

To do its job, UltraMail connects to the servers of the e-mail provider you
configure and transmits:

- your credentials (password, app password or OAuth2 token) to sign in;
- the messages you send, with their recipients, subject, text and attachments;
- requests for your folders, message headers, message bodies and flags
  (read, answered, deleted), and the changes you make to them.

The incoming server is an IMAP or a JMAP server, the outgoing one an SMTP
server (a JMAP account without one sends through JMAP).

**Recipient:** your e-mail provider, as its own controller. Its privacy policy
applies to what it does with your mail. **Encryption:** UltraMail uses TLS for
every connection by default and verifies the server's certificate.
**Legal basis:** this is the service you ask for when you add the account
(Art. 6(1)(b) GDPR). **Setting:** none; without it UltraMail cannot work.

## 5. Other servers UltraMail contacts, and why

### 5.1 Finding your provider's server settings (account setup)

When you add an account, UltraMail works out the server settings from your
address. For the most common providers (Gmail, Outlook, Yahoo, iCloud, GMX,
web.de, mailbox.org, Posteo and others) it uses a built-in table and contacts
nobody. For any other domain it asks, in this order:

1. Whether your provider offers JMAP: a DNS lookup of the `_jmap._tcp` SRV
   record of your domain through your system's resolver, and
   `https://<your domain>/.well-known/jmap` (or the host the SRV record
   names) — your own provider's servers.
2. `https://autoconfig.<your domain>/mail/config-v1.1.xml` and
   `https://<your domain>/.well-known/autoconfig/mail/config-v1.1.xml` —
   your own provider's servers.
3. `https://autoconfig.thunderbird.net/v1.1/<your domain>` — the Thunderbird
   provider database operated by MZLA Technologies Corporation (Mozilla).
   Mozilla's privacy policy applies to the request.

**All of these requests carry the domain of your address only**
(`example.com`), never the address itself. The autoconfig format allows a
client to send the full address; UltraMail does not. When none of them
answers, UltraMail shows a page for the server settings, and connects to the
servers you enter there.

**Data transmitted:** the domain of your e-mail address and your IP
address. **Purpose:** to configure the account without asking you
for server settings. **Legal basis:** Art. 6(1)(b) and (f) GDPR; the lookup
is a one-off during setup. **Setting:** none, but you can cancel the lookup
and enter server settings by hand; the lookup is then not made.

### 5.2 Signing in with Google, Microsoft or Yahoo (OAuth2)

Gmail, Outlook / Microsoft 365 and Yahoo accounts sign in through the
provider's own consent page in your web browser (OAuth2 authorization code
with PKCE). UltraMail opens the page, you sign in with the provider, and the
provider hands UltraMail a token that it stores in the vault and uses for IMAP
and SMTP. Your provider password is never seen by UltraMail.

The sign-in passes through the **ULTRA OS sign-in service** at
`oauth-callback.ultraos.eu`, operated by ULTRA OS Development GmbH (the
controller named in section 1): it holds the OAuth client
registration UltraMail signs in as (so no secret ships in the program) and it
is the address the provider sends your browser back to after you approve.
UltraMail sends it the provider's name, the e-mail address you typed (as the
sign-in hint) and a one-time PKCE challenge; the provider sends it a one-time
authorization code; UltraMail then exchanges that code, and later the refresh
token, through the service. The service keeps a sign-in in memory for at most
ten minutes and stores nothing - no token, no address - on disk; its web
server logs the usual connection data (your IP address, time, path), deletes
the log after 14 days, and keeps the authorization code out of it. Where the sign-in
is configured to run directly with an OAuth client of your own (the project's
documentation describes how), the service is not contacted.

**Data transmitted:** the e-mail address you typed (as a sign-in hint), and
whatever you enter on the provider's page, to the provider; the provider's
name, that address, the one-time code and the tokens in transit, and your IP
address, to the sign-in service. **Recipients:** Google, Microsoft or Yahoo, as its
own controller (the provider's privacy policy names the company of the group
that is responsible in your country); and ULTRA OS Development GmbH, as the
operator of the sign-in service (section 1). **Legal basis:** Art. 6(1)(b)
GDPR; the provider requires this method, and the service is how UltraMail
performs it. For the connection log: Art. 6(1)(f) GDPR, our interest in
running the service securely. **Setting:** you can use an app password instead
where the provider offers one; then neither the browser sign-in nor the
service is involved. You can withdraw UltraMail's access at any time in the
settings of your account with the provider.

**Google user data.** With a Gmail account signed in this way, UltraMail
receives your Gmail messages and sends mail in your name through Google's
servers. It uses this data only to show, search, organise and send your mail
on your device, as described in this declaration. Your mail is stored on your
device only, and it is not transferred to us, not sold or passed on to anyone
else, not used for advertising, and not read by any person at ULTRA OS
Development GmbH. The tokens pass through the sign-in service as described
above and are not stored there.
UltraMail's use of information received from Google APIs adheres to the
[Google API Services User Data Policy](https://developers.google.com/terms/api-services-user-data-policy),
including the Limited Use requirements.

**Yahoo user data.** With a Yahoo account, UltraMail receives your Yahoo Mail
messages from Yahoo's servers and sends mail in your name through them. It
uses this data only to show, search, organise and send your mail on your
device, and for the functions on your device that section 5.5 describes. It
does not access Yahoo Contacts or Yahoo Calendar. Your mail is stored on your
device only, and it is not transferred to us, not sold or passed on to anyone
else, not used for advertising, for user profiles or target groups, or to earn
money in any other way, and not read by any person at ULTRA OS Development
GmbH. The tokens of the browser sign-in pass through the sign-in service as
described above and are not stored there.

### 5.3 Pictures in HTML mail ("remote images")

A message may reference pictures hosted on the sender's web server. Loading
such a picture tells that server that, and when, the message was opened, and
reveals your IP address; marketing mail uses this to track opens. UltraMail
therefore does **not load remote pictures by default** from unknown senders.
The default policy (*Settings → Privacy → Images*) is *trusted senders only*:
pictures load automatically only from people in your address book, from
senders you have allowed with "Always from …", and from websites you have
listed as trusted. For anyone else a bar in the reading pane asks each time.
You can switch the policy to *never* or to *always*; even *always* skips junk
and suspicious mail.

**Data transmitted:** your IP address and the picture's URL to the server
hosting the picture, at the moment you (or the policy) load it.
**Recipient:** the sender or its hosting provider. **Legal basis:** your
choice (Art. 6(1)(a) GDPR). **Setting:** *Settings → Privacy → Images*.

### 5.4 Sender icons

Next to each sender UltraMail shows a badge: for about 400 well-known services
(banks, shops, parcel carriers, social networks …) their icon, for everyone
else a monogram. Two optional downloads are involved:

- **Icons of known services.** The first time a known service appears in your
  inbox, UltraMail downloads its icon (favicon) once from that service's own
  website — for example `https://www.paypal.com/favicon.ico`. The service's
  web server learns your IP address and that a copy of UltraMail requested its
  icon. It does **not** learn which message you received or your e-mail
  address. The icon is then kept in the cache.
- **Website icons of other senders.** For a sender that is not a known
  service, UltraMail may read the home page of the domain it writes from to
  find the site's icon. The sender's web server learns that someone at your IP
  address looked at its home page, though not which message or who you are.
  This is done at most once a week per domain, only for mail that passed
  UltraMail's spam and phishing scan, and never for the junk folder.

Both downloads are **off by default**: a fresh installation contacts nobody
but your mail provider until you turn them on in *Settings → Privacy → Sender
icons* (*Download the icons of known senders*, *Show other senders' website
icons*), separately. With the first switch off, nothing at all is downloaded
for badges. Icons already downloaded keep being shown until you delete the
cache folder.

**Data transmitted:** your IP address and a request for the icon or home
page. **Recipients:** the operators of the respective websites.
**Legal basis:** your consent, given by turning the switch on and withdrawn
by turning it off (Art. 6(1)(a) GDPR). **Setting:** *Settings → Privacy → Sender icons*.

### 5.5 Spam and phishing scan, and other functions that read your mail

UltraMail scores every incoming message for spam and phishing signs (forged
sender domains, requests for credentials, failed DKIM / SPF / DMARC results
reported by your own mail server, and others) and shows a warning badge.
**This scan runs entirely on your device.** No message content, address or
link is sent to us or to any reputation service.

The other functions that read your messages also work on your device alone:
the search, the "waiting for reply" counter, the contacts UltraMail adds by
itself (section 3), the button that copies a one-time code from a message, and
the recognition of mailing lists you can unsubscribe from (section 5.10).

### 5.6 Attaching a cloud link

*Cloud link…* in the compose window uploads a file to a cloud storage account
of yours, or picks one that is already there, and puts its share link into the
message. You can add accounts with Nextcloud / ownCloud, Dropbox, OneDrive,
Google Drive, the ULTRA OS Cloud, Cloudflare R2 (a bucket of your own), or a
WebDAV, FTP or SFTP server. UltraMail contacts such a service only when you
use the feature. The file and your credentials for that service go to the
service you chose, under its own privacy policy. Dropbox, OneDrive and Google
Drive sign in through the browser and the ULTRA OS sign-in service as
described in 5.2; the service's recipients and legal basis apply.

The **ULTRA OS Cloud** is a service of ULTRA OS Development GmbH. If you add
such an account, you sign in to it at `account.ultraos.eu`, and the files you
upload are stored with us. UltraMail never puts anything there by itself.
**Legal basis:** Art. 6(1)(b) GDPR.

### 5.7 Links you click

A link in a message opens in your web browser. From then on the browser's and
the linked site's privacy policies apply. UltraMail does not check links
against any online service; a link in a message its own scan found suspicious
asks before it opens.

### 5.8 Notifications and the desktop feed

UltraMail reports new mail through the notifications of your operating
system (a notification on screen that names the new messages), and on
ULTRA OS to the desktop's message centre over a local interface
(UltraMessage). This stays on your device. *Settings → Display →
Notifications* turns the notification off.

### 5.9 Spell checking

Spell checking in the composer uses dictionaries installed on your computer
(Hunspell or the system spell checker). Nothing you type is sent anywhere.

### 5.10 Unsubscribing from a mailing list

A newsletter usually names, in a header of its messages, how to leave the
list. When you choose *Unsubscribe* on such a message and confirm the
question, UltraMail does what that header asks for: it sends one request to
the web address the sender named (the "one-click" method), or opens the
sender's unsubscribe page in your browser, or prepares a message to the
sender's unsubscribe address for you to send. Nothing is sent before you
confirm, and never by itself.

**Data transmitted:** your IP address and the address the sender put in the
message, which normally identifies your subscription. **Recipient:** the
sender of the mailing list or its mailing service. Unsubscribing tells the
sender that your address is read; UltraMail says so before you confirm for a
message in the spam folder. **Legal basis:** your request (Art. 6(1)(a)
GDPR). **Setting:** none needed; it happens only when you ask.

### 5.11 Signed and encrypted mail (S/MIME and OpenPGP)

UltraMail can sign and encrypt the mail you send and check and decrypt the
mail you receive. All of it happens on your device. An S/MIME certificate is
checked against the certificate authorities your computer already trusts;
UltraMail asks no online service whether a certificate is still valid, and
looks no key up on a key server. For OpenPGP it uses the GnuPG installation
and keyring on your computer. A message you sign carries your certificate or
names your key, as signing requires; it goes to the recipients of the
message and nobody else.

### 5.12 A proxy

If a proxy is set - in *Settings → Mail → Proxy* (the proxy all ULTRA OS
applications share), or a SOCKS proxy in your system's settings - UltraMail's
connections to your mail servers and to the sign-in go through it. The
proxy's operator sees which servers you connect to and when; the content
stays encrypted with TLS between UltraMail and the server.

### 5.13 App stores (installation and updates)

If you install UltraMail from an app store (the Microsoft Store, for
example), the download, the updates and any payment are handled by the
store's operator under its own privacy policy. The operator may also collect
diagnostic data about the applications it delivers, such as crash reports,
according to your operating system's diagnostic settings. From the store we
receive the statistics it gives every publisher (numbers of downloads and of
failures, for example); we cannot identify you from them.

Our own UltraStore and the downloads on ultraos.eu are services of ours. When
you fetch UltraMail there, their web servers receive the connection data every
website receives (your IP address, the time, the file). That happens in the
store or your browser; UltraMail itself does not contact them.

## 6. What we do not do

UltraMail does not:

- create or require an account with ULTRA OS Development GmbH;
- send usage statistics, analytics, crash reports or diagnostic data to us or
  anyone else;
- check for updates by contacting our servers;
- show advertising or contain third-party advertising or tracking SDKs;
- read your messages for any purpose other than showing them to you and the
  functions on your device that section 5.5 describes;
- sell your data, or disclose it to anyone beyond the connections that
  sections 4 and 5 describe.

UltraMail sends data to us in two cases only: through the sign-in service,
whose connection log is deleted after 14 days (section 5.2), and when you
yourself store a file in an ULTRA OS Cloud account (section 5.6).

## 7. Your rights

Under the GDPR you have the rights of access (Art. 15), rectification
(Art. 16), erasure (Art. 17), restriction of processing (Art. 18), data
portability (Art. 20) and objection (Art. 21), the right to withdraw a consent
at any time for the future (Art. 7(3); turning the setting off is enough), and
the right to lodge a complaint with a supervisory authority (Art. 77). The authority responsible
for us is the Landesbeauftragte für Datenschutz und Informationsfreiheit
Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213 Düsseldorf, Germany.

Because UltraMail stores your data on your own device, you exercise these
rights directly in the application: you can read, correct and delete
everything yourself, and the mail of an IMAP or JMAP account stays on your
provider's server, where any other mail program can fetch it. For data
held by your e-mail provider, Google, Microsoft, Yahoo, Mozilla or the
operators of the websites named in section 5, please contact them; they are
the controllers for that processing.

For the data our sign-in service processes, and for any question about this
declaration, write to [info@ultraos.eu](mailto:info@ultraos.eu).

## 8. Children

UltraMail is a general-purpose mail program and is not directed at children.
It collects no data about its users for us, and no age verification takes
place.

## 9. Changes to this declaration

We update this declaration whenever UltraMail's data flows change, for example
when a feature that contacts a server is added. The version and date at the
top identify the current text; earlier versions are available in the project's
source repository.
