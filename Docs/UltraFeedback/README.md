# UltraFeedback

## Overview

UltraFeedback is where a person tells the ULTRA OS project something: an
error they hit, a feature they wish for, an app or service they propose, or
a programming task they want to ask about - and where they ask the team for
help with their account, a purchase or their storage. It ships as `Apps/UltraFeedback`,
a window built from UltraCanvas elements, and as `UltraFeedbackCore`, the
client of the feedback service.

- Version: its own, from the first line of
  [`Docs/UltraFeedback/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Feedback*), which answers it under `/feedback/` of the store's address.
  `--service URL` (or the environment variable `ULTRAFEEDBACK_SERVICE`)
  uses another; the default is `https://store.ultraos.eu/feedback`.
- Account: the board and the roadmap are read without signing in. Sending,
  voting, following and commenting take an
  [UltraAccount](../UltraAccount/README.md): the window reads the session
  UltraAccount keeps for the machine, and "Sign in" at the top right opens
  the UltraAccount app, where a person signs in or creates the account. The
  window follows - no password is typed here.

## What can be sent

| Kind | Asked for besides title and description | Seen by |
|---|---|---|
| Error report | steps, what was expected, what happened, how often, app version, system, output | everyone, unless marked private |
| Feature wish | how important it is; for the framework and the libraries the API it concerns | everyone |
| App or service proposal | who it is for, what exists today, what it would do | everyone |
| Programming inquiry | what the task is, time frame, budget, how to be reached | the sender and the team only |
| Help | what it is about: the account, the cloud storage, a purchase, an app one publishes, a decision one got, or something else | the sender and the team only |

Every item but a question of *Help* names what it is about, picked from one list:

- **Apps** - every application the project ships (internal tools are not
  listed);
- **Framework and libraries** - UltraCanvas itself (with a second picker
  for the part: layout, text, menus and dialogs, ...) and each library:
  FileLoader, UltraAI, UltraNet, UltraCrypt and the others;
- **Other** - with a field for what it is.

The list is `Server/UltraStorePortal/ultrastore_portal/feedback/products.json`: the service
serves it, the app has it compiled in for the first start and keeps the
service's latest copy in its data folder, so a new app appears in the picker
without a new build.

While the title is typed, the form looks for items already on the board that
say the same and offers them to vote for instead.

Fields that describe the sender's machine or how to reach them (system,
output, contact, budget) are never shown on the board, whatever the item's
visibility.

## Get help

*Get help* beside *New feedback* - or *Help* in the form's list - asks the
ULTRA OS team a question. Nobody else reads it, and it is never on the board.

- **While it is written** the form shows up to three answers of the team's that
  may fit, in the person's language. What is typed is sent to the service for
  that, without the account's name on it, and not kept.
- **The conversation** is under *My items*, with its state: *New*, *In
  progress*, *Waiting for you* (the team asked something) or *Solved*.
- **An answer to a solved one** opens it again for 30 days. Later the form opens
  with what was typed and starts a new question that goes on with the old one.
- **Without being signed in** the button offers the sign-in, or the help page in
  the browser (`<store>/help/`), where an email address is enough - for
  somebody who cannot sign in any more, that is the way.

Two years after it was solved the words, the files and the address of a
question are removed from the service.

## The window

- **Board** - every public item, filtered by kind, by app or library and by
  status, sorted by votes, by date or by activity, and searched from the
  field at the top. Selecting one opens it beside the list: its status, the
  fields, the conversation with the team, and Vote / Follow.
- **Roadmap** - what is planned, in progress and shipped, in three columns.
- **My items** - what the person sent, private items included, with a badge
  on each the team has answered since it was last opened. The count beside
  the entry in the side bar is the number with something unread.
- **Following** - the items of others the person follows.
- **New feedback** - the form.
- **Get help** - the same form for a question to the team.

## Files

*Attach files* under the form adds a screenshot, a log or a file that shows
the problem - up to eight, each at most 10 MB; they are sent with the item.
One's own item shows its files with their sizes: *Open* shows a picture or
a text in the window, *Save* keeps a copy, and *Attach files* adds more
later, when the team asks for a log. Only the sender and the team can open
a file; on the board others see that there is one, not what is in it.

## The language of an answer

The form tells the service which language the app speaks. The team's
standard replies are kept in every language the applications speak, and the one in the sender's
language is what the team sends - English where a reply has no such text.

## Opened from another application

```
UltraFeedback --kind error --product app.ultratexter --app-version 1.4.2
```

opens the form with the kind, the product and the version filled in:
`--kind` is `error`, `feature`, `proposal`, `inquiry` or `help`; `--product` is
an id from the list (`app.<name>`, `lib.<name>`) or `other`.

```
UltraFeedback --about order:39da8074b53b42529ab66b89f300f122
```

opens it as a question to the team, with what it is about already chosen:
`account`, `storage`, `order:<number>`, `app:<id>`,
`decision:<publisher|app|release|review|affiliate|storage>:<id>`. The service
takes only what is the person's own. A caller gives `--about` alone, without
`--kind`: a version of UltraFeedback from before this option skips it and opens
its window, where `--kind help` would open the form of a public report.
*Get help* beside a purchase in UltraStore and in UltraAccount does this.

*Report a problem* in the menus of ArtCreator, UltraTexter, UltraPaint,
UltraOffice and UltraClipboard does exactly that, with the
application and its version filled in.

Those applications start `UltraFeedback` by name: beside their own executable
first, then - run from a CMake build tree, as an IDE debugs them - in the
tree's other output folders (`build/`, `build/bin/`, their `Debug/` ...), then
on the `PATH` (`UltraCanvasDesktopShell::LaunchProgram`). A package that
carries one of them therefore carries UltraFeedback in the same folder, or the
entry answers *UltraFeedback could not be started*.
`package-linux.sh` refuses to make a package where a program started by name
was built and left out; `package-win.sh` and `package-macos.sh` take it with
the other applications. The packages of one application for a store carry it
beside the application's executable, as `scripts/companion_programs.txt`
lists it: UltraStore's (`scripts/package-store-app.sh`; on macOS the bundle
`package-macos.sh --store-app` cuts, with UltraFeedback in its
`Contents/MacOS/`) and the Microsoft Store's (`package-win-msix.sh --app`).
In a CMake build every application with *Report a problem* depends on the
UltraFeedback target, so building one of them alone builds it too.

## Hearing of an answer

- **In the app**: the count beside *My items*, and the badge on each item.
- **On the desktop**: while UltraFeedback runs, an answer or a new status on
  one of the person's items is a notification; a click on it opens the
  item. It needs the UltraMessage bus of the desktop.
- **By email**: the team's answer is also mailed to the UltraAccount's
  address, in the language the item was sent in. *Email me answers* in the
  side bar turns that off and on; a service without a mail server sends
  none.

## Not in this version

Drafts kept while offline, and a notification while UltraFeedback is not
running (the email covers that). The team's side is
[UltraFeedback Admin](../UltraFeedbackAdmin/README.md).
