#### 2027-01-02 *0.1.8*
- **Get help: a question only you and the team read.** The new button beside *New feedback* (and *Help* in the form's list) asks the ULTRA OS team about
  your account, your storage, something you bought, an app you publish or a decision you got. What it is about is picked from a list. While you write, the form
  shows the answers of the team's that may fit already. The conversation is under *My items* and reads *New*, *In progress*, *Waiting for you* or *Solved*.
  - UltraStore's purchases and UltraAccount have a *Get help* of their own, which opens the form with the right thing chosen
    (`UltraFeedback --about order:<number>`, `--about account`).
  - Who cannot sign in, or has no account, is led to the help page in the browser: an email address is enough there.
  - Writing into a question that was solved more than 30 days ago starts a new one that goes on with it; what was typed is not lost.
- **Sending works after the form was open for a long time.** The form kept the sign-in of the moment it opened, which is good for an hour at most: sent later,
  or opened by another application's *Report a problem* after a longer break, the item was refused.

#### 2027-01-02 *0.1.7*
- **A lost connection is explained in the system's language** when a report
  cannot be sent, no longer in the network library's English.

#### 2027-01-01 *0.1.6*
- **"New item" shows all of its texts.** The sentence at the end, who can read
  the report, was cut off, and the checkbox *Keep this report between me and
  the team* ran past the edge in Greek and Russian. The checkbox takes a second
  line there.

#### 2026-12-16 *0.1.5*
- **"Following" in the sidebar and on an item's button are two texts now.**
  The sidebar's entry names a list (the items you follow), the button a
  state (you follow this one); English has one word for both, most
  languages do not, and both showed the state's wording. The sidebar's is
  its own catalogue entry (`TrC("list", "Following")`), translated in all 30
  languages, and the button's tooltip names the sidebar entry as it reads.

#### 2026-12-16 *0.1.4*
- **UltraFeedback speaks all 30 languages.** Its 151 texts had no
  translation in any language. All are translated now, each language drafted
  against its catalogues' own terms and read a second time by an
  independent reader.
- **The form's *About* row and the status *New* mean what they say.** Both
  took the shared translation of those words, which means something else:
  the row that asks which application a report concerns read *About this
  program* (German *Über*, Hungarian *Névjegy*, Russian *О программе*), and
  a report that has just come in carried the File menu's *New* (Russian
  *Создать*). Each has an entry of its own now (German *Betrifft* and
  *Neu*).

#### 2026-12-13 *0.1.3*
- **Started from the store packages and from a debug build.** *Report a
  problem* found no UltraFeedback in UltraStore's and the Microsoft Store's
  package of one application, nor beside UltraPaint, ArtCreator, UltraOffice
  and UltraClipboard in a CMake build tree, where it is in `bin/`. The
  packages carry it beside the application now (`scripts/companion_programs.txt`),
  and the lookup searches the build tree's output folders (the framework's
  changelog).

#### 2026-12-12 *0.1.2*
- **A theme of its own: System, Light or Dark.** A Theme button in the top bar opens the choice. System follows the desktop, Light and Dark hold for UltraFeedback alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-05 *0.1.1*
- **The feedback service is part of the UltraStore portal** (`Server/UltraStorePortal`, its README's *Feedback*) and no longer a service of its own. The address is the same, `https://store.ultraos.eu/feedback`, and so is everything the window asks. The product list compiled into the app is read from `Server/UltraStorePortal/ultrastore_portal/feedback/products.json`.
- The name others read beside what a person wrote is the one given to the UltraAccount; an account without a name shows as *User* and four characters, never as part of its email address.

#### 2026-12-02 *0.1.0*
- **UltraFeedback: tell the ULTRA OS Project what goes wrong, what is
  missing, what should exist and what you need programmed.** Four kinds of
  item, each with a short form of its own: an error report, a feature wish,
  a proposal for an app or a service, and an inquiry about programming work.
  Every form names what it is about from one list - every ULTRA OS app, the
  framework and each of its libraries (FileLoader, UltraAI, UltraNet and the
  rest), or *Other* with a name typed in; internal tools are not offered. A
  report about a library asks a developer's questions instead: the version
  or commit, platform and compiler, the smallest code that shows it. While
  the title is typed, the items already on the board that resemble it are
  named, so a vote can take the place of a duplicate.
- **The public board, read without signing in.** Search it, filter it by
  kind, product and status, order it by votes, age or activity; open an item
  to read its conversation; see what is planned, in progress and shipped on
  the roadmap. Voting, following, commenting and sending take an
  **UltraAccount**: *Sign in* opens UltraAccount, and this window follows
  the session the two share.
- **My items**, with what is new on each: the team's answers and every
  change of status count as unread until the item is opened. An inquiry is
  always between the person and the team; an error report can be kept so
  too, and what a machine says about itself is read by the team alone.
- **Started by another application**: `UltraFeedback --kind error --product
  app.texter --app-version 1.70` opens the form filled in that far.
- The window follows the theme, light and dark, and rebuilds its lists
  when the desktop changes its look. Headings are kept small: a card's title
  is the body size in bold, and its status sits at the card's top right.
- **Statuses a sender can follow**: *New*, *Accepted*, *Questioned* (the
  team asked something), *Verified* (an error the team reproduced), *Under
  review*, *Planned*, *In progress*, *Shipped*, *Rejected* and *Forwarded to
  email*; an inquiry also *Quoted*, *In work* and *Delivered*. Each change
  and each answer of the team counts as unread under *My items*.
- **Files**: *Attach files* under the form sends a screenshot, a log or a
  file that shows the problem with the item (up to eight, 10 MB each), and
  more can be added to one's own item later. An item lists its files with
  their sizes; whoever sent them opens a picture or a text in the window
  (*Open*) or keeps a copy (*Save*). Others on the board see that there is
  a file, never its content.
- **Answers in the sender's language**: the form says which language the
  app speaks, so the team's standard reply arrives in it (English where a
  reply has no such text yet).
- **Hearing of an answer**: the team's answer is also mailed to the
  UltraAccount's address, in the item's language (*Email me answers* in the
  side bar turns it off), and while UltraFeedback runs an answer or a new
  status is a notification on the desktop that opens the item.
- **Report a problem** in the menus of ArtCreator, UltraTexter, UltraPaint,
  UltraOffice and UltraClipboard opens the form with the
  application and its version filled in.
- The service is `Server/UltraFeedback`. Drafts are not in this release.
