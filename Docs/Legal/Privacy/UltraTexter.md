# Privacy declaration — UltraTexter

**Version 0.1 (draft for legal review) · 2 January 2027**

This declaration explains what personal data the **UltraTexter** application
(the text and Markdown editor, whose program is named Texter) processes, where
that processing happens, which third parties it contacts and why, and what
rights you have under the General Data Protection Regulation (GDPR). It is
published at [https://ultraos.eu/ultratexter-privacy/] and covers UltraTexter
on Linux, Windows, macOS and ULTRA OS, whether it is installed on its own (the
Microsoft Store, for example) or as part of the UltraCanvas applications. It
does not cover the website itself, other ULTRA OS applications, or ULTRA OS
online services such as the UltraStore, the ULTRA OS account and the ULTRA OS
Cloud.

> **Review status.** This text was drafted from the source code and
> documentation of UltraTexter 1.111. Open: the address of its page on
> ultraos.eu, in square brackets above. No lawyer has reviewed it yet. To
> confirm in that review: that no data protection officer has to be appointed
> (§ 38 BDSG; if one is, section 1 names the contact).

## 1. Who is responsible

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Germany

E-mail: [info@ultraos.eu](mailto:info@ultraos.eu)

## 2. The short version

- UltraTexter is an editor that runs **on your own computer**. The documents
  you write stay where you save them; UltraTexter sends them nowhere.
- UltraTexter **needs no server** and works without a network connection.
- UltraTexter has **no account with us**, sends us **no usage statistics,
  crash reports or telemetry**, contains **no advertising** and performs **no
  update check** that would contact our servers. ULTRA OS Development GmbH
  does not receive, store or see what you write.
- Two functions can use the network, and only when you use them: **Translate
  Selection** (a language model that runs on your computer and has to be
  downloaded once, or a server or online service if your computer was set up
  for one) and **printing** (the printers on your local network). Section 5
  describes them.
- UltraTexter is open-source software. Anyone can verify these statements
  against the source code.

## 3. What UltraTexter stores on your device

UltraTexter keeps its own files in two folders of your user account:

- its **settings folder**: `~/.config/UltraTexter/` on Linux (or
  `$XDG_CONFIG_HOME/UltraTexter/`), `~/Library/Application Support/UltraTexter/`
  on macOS and `%APPDATA%\UltraTexter\` on Windows;
- its **data folder**: `~/.local/share/UltraTexter/` on Linux (or
  `$XDG_DATA_HOME/UltraTexter/`), and the same folders as above on macOS and
  Windows.

| Data | What it is | Where |
|---|---|---|
| Your documents | The files you open and save. UltraTexter reads and writes them where they are and keeps no copy of its own, apart from the autosave copies below | wherever you save them |
| Settings | Your choices: fonts, theme, toolbars, spelling language, autosave and the like | `config.ini` in the settings folder |
| Recent files | The paths of the files and folders you opened last, for the *Recent Files* menu. *Clear Recent Files* empties the list | `recent_files.txt` in the settings folder |
| Search history | The texts you last searched for and replaced with | `search_history.txt` in the settings folder |
| Autosave copies | While a document has changes you have not saved, a copy of it, written every minute, so that your work survives a crash. The copy is deleted when you save or close the document; one left behind by a crash is offered for recovery at the next start | `Autosave/` in the data folder |
| Your dictionary and replacement list | The words you add to the spelling dictionary and the replacements you define for *Correct Spelling as You Type*. All UltraCanvas applications on your computer share them | `UserDictionary.txt`, `ReplacementList.txt` in the folder `UltraCanvas` beside the data folder |
| A language model | Only if you install one for *Translate Selection* (see 5.1): the model's files and the program that runs it, shared with the other ULTRA OS applications that use one | the folder of the local AI runtime |
| Crash dump (Windows only) | If UltraTexter crashes, Windows' memory image of the program at that moment, for diagnosis. It can contain parts of the documents that were open. It stays on your device unless you send it to someone yourself | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

### 3.1 How sensitive data is protected

UltraTexter holds no passwords, keys or account data. Its files are ordinary
files of your user account, protected as your other files are: by your
operating system's sign-in and, where you use it, by the encryption of your
disk. UltraTexter does not encrypt your documents or its autosave copies.

### 3.2 Who can read this data

Only you, and anyone who has access to your user account on the computer or to
its backups. UltraTexter does not upload, synchronise or copy these folders
anywhere. Deleting the two folders removes everything UltraTexter keeps; your
documents are not in them and stay.

### 3.3 Our role

Because this processing happens on your device, under your control and for
your own purposes, ULTRA OS Development GmbH is **not the controller** of this
data within the meaning of Art. 4(7) GDPR. We describe it here for
transparency, and because the platforms and stores through which UltraTexter
is distributed require a privacy declaration.

## 4. Data UltraTexter sends to a server to do its job

None. Editing, searching, spell checking, the Markdown view, autosave and
saving all happen on your computer. There is no server UltraTexter has to
reach, and no data it sends by itself.

## 5. Servers UltraTexter can contact, and why

### 5.1 Translate Selection

*Edit → Translate Selection* translates the text you selected with a language
model. Where the text goes depends on what does the translating:

- **A model on your computer (the default).** The translation runs on your
  device and the text does not leave it. If no model is installed yet,
  UltraTexter asks whether to download one. If you agree, the model's files
  and the program that runs them are downloaded once, from the services that
  host them: chiefly Hugging Face (Hugging Face, Inc., USA) for the models and
  GitHub (GitHub, Inc., USA) for the program. These services receive your IP
  address and the name of the file requested, as for any download, and not
  the text you translate.
- **A model server or an online AI service, only where your computer was set
  up for one.** If you run a model server of your own (on this or another
  computer of yours), the translation can run there. An online AI service is
  used only when the system's configuration names it as the translator - a
  setting that you, or whoever administers your computer, made. In both cases
  the selected text and the target language are sent to that server; an
  online provider handles them under its own privacy policy. UltraTexter
  never turns to an online service by itself.

**Data transmitted:** for the download, your IP address and the requested
file; with a model server or an online service, the selected text.
**Recipients:** the hosting services named above; or the server or AI provider
that was set up, the provider as its own controller. **Legal basis:** your
consent, given when you agree to the download or set the service up
(Art. 6(1)(a) GDPR). **Setting:** decline the download, or do not use the
function; nothing is sent then.

### 5.2 Printing

When you print, the print dialog looks for printers on your local network and
sends the document to the printer you choose. This stays within your network;
nothing goes to us or to the Internet.

### 5.3 Links, the website and feedback

A link in a document opens in your web browser, and so do *Info → Feedback*
and the link to our website in the About window. From then on the browser's
and the site's privacy policies apply. The feedback address tells our website
that the feedback is about UltraTexter, and nothing about you or your
documents.

A picture that a Markdown document refers to by a web address is **not
loaded**: UltraTexter shows its address in place of the picture. Pictures
stored on your computer are shown.

### 5.4 Report a problem

*Info → Report a problem* starts the UltraFeedback application, where it is
installed, and hands it two things: that the report is about UltraTexter, and
its version. Nothing is sent before you send the report in UltraFeedback,
whose own privacy declaration applies.

### 5.5 Spell checking

Spell checking and *Correct Spelling as You Type* use the dictionaries installed on
your computer (Hunspell or the system spell checker) and your own dictionary
and replacement list (section 3). Nothing you type is sent anywhere.

### 5.6 App stores (installation and updates)

If you install UltraTexter from an app store (the Microsoft Store, for
example), the download, the updates and any payment are handled by the
store's operator under its own privacy policy. The operator may also collect
diagnostic data about the applications it delivers, such as crash reports,
according to your operating system's diagnostic settings. From the store we
receive the statistics it gives every publisher (numbers of downloads and of
failures, for example); we cannot identify you from them.

Our own UltraStore and the downloads on ultraos.eu are services of ours. When
you fetch UltraTexter there, their web servers receive the connection data
every website receives (your IP address, the time, the file). That happens in
the store or your browser; UltraTexter itself does not contact them.

## 6. What we do not do

UltraTexter does not:

- create or require an account with ULTRA OS Development GmbH;
- send usage statistics, analytics, crash reports or diagnostic data to us or
  anyone else;
- check for updates by contacting our servers;
- show advertising or contain third-party advertising or tracking SDKs;
- send your documents, or anything you type, to us;
- sell your data, or disclose it to anyone beyond the connections that
  section 5 describes.

No data reaches us through UltraTexter: we hold no personal data about its
users and cannot identify you from your use of the application.

## 7. Your rights

Under the GDPR you have the rights of access (Art. 15), rectification
(Art. 16), erasure (Art. 17), restriction of processing (Art. 18), data
portability (Art. 20) and objection (Art. 21), the right to withdraw a consent
at any time for the future (Art. 7(3)), and the right to lodge a complaint
with a supervisory authority (Art. 77). The authority responsible for us is
the Landesbeauftragte für Datenschutz und Informationsfreiheit
Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213 Düsseldorf, Germany.

Because UltraTexter stores your data on your own device, you exercise these
rights directly on your computer: your documents and the files of section 3
are yours to read, change and delete. For data held by Hugging Face, GitHub,
an AI provider that was set up or the operator of an app store, please contact them;
they are the controllers for that processing.

For any question about this declaration, write to
[info@ultraos.eu](mailto:info@ultraos.eu).

## 8. Children

UltraTexter is a general-purpose editor and is not directed at children. It
collects no data about its users for us, and no age verification takes place.

## 9. Changes to this declaration

We update this declaration whenever UltraTexter's data flows change, for
example when a feature that contacts a server is added. The version and date
at the top identify the current text; earlier versions are available in the
project's source repository.
