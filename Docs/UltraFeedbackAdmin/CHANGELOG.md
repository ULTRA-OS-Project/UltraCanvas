#### 2026-12-16 *0.1.3*
- **UltraFeedback Admin speaks all 30 languages.** Its 153 texts had no
  translation in any language. All are translated now, each language drafted
  against its catalogues' own terms and read a second time by an
  independent reader.
- **The product row is captioned for what it is.** *About* took the shared
  translation *About this program*; it has the form's own entry now, and
  the text that explains the form's list names it the same way.

#### 2026-12-12 *0.1.2*
- **A theme of its own: System, Light or Dark.** A Theme button in the top bar opens the choice. System follows the desktop, Light and Dark hold for UltraFeedback Admin alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-05 *0.1.1*
- **The feedback service is part of the UltraStore portal** (`Server/UltraStorePortal`, its README's *Feedback*): the same address and the same calls. The staff token is the portal's `ULTRASTORE_PORTAL_FEEDBACK_STAFF_TOKEN`, and the mail an answer and a forward go out by is the portal's (`ULTRASTORE_PORTAL_SMTP_URL`).
- **The team signs in at the portal.** An operator's account is a portal account with a role (admin, support, reviewer, auditor); the window sends the email, the password and - for an account with two-factor sign-in - the code to the portal's `POST /v1/operators/signin`. The *Sign-in service* is the portal's root, `https://store.ultraos.eu` by default (it was the marketplace service's address; that service is removed). A setting that still names another address is changed in the sign-in dialog, with `--signin-service` or `ULTRAFEEDBACK_ADMIN_SIGNIN_URL`.
- **Sign out ends the session at the portal.** *Sign out* forgot the session on this machine and left it good until its hours were over; it now also ends it at the portal (`POST /v1/operators/signout`), so the token is good nowhere afterwards. The window is signed out at once whatever the portal answers, and says so when the portal could not be reached. A window signed in with the service's static staff token has no session to end.

#### 2026-12-02 *0.1.0*
- **UltraFeedback Admin: the team's side of UltraFeedback.** Sign in with
  the operator account UltraStore Operator uses (two-factor code included),
  or with the service's staff token; the role decides what the window
  allows - an auditor reads, everyone else also answers and changes.
- **The lists**: *Inbox* (what is new and nobody has touched, the oldest
  first, with its count in the side bar), *Open*, *Assigned to me*,
  *Inquiries*, and *Everything* with filters for kind, app or library,
  status and order, and a search that covers the private items too.
- **An item's triage**: status (the statuses of its kind), priority, who it
  is assigned to, the release it is meant for, its kind, what it is about
  (every app and library, the internal tools too, and the part), and
  whether the board shows it. One *Save* sends what changed.
- **The conversation**: an answer the sender reads - and everyone, when the
  item is on the board - or a note only the team reads, marked as such in
  the thread. The private answers of the form (system, output, contact,
  budget) are shown here.
- **Standard replies**: above the answer box a list of ready-made texts
  for the item's kind - *Accepted*, *Bug verified* ("Thanks for your
  feedback entry. We could reproduce the problem and will inform you when
  the bug is fixed."), *Feature will be considered*, *Question to the
  sender*, *Forwarded to email*, *Rejected*, *Planned*, *Work has started*,
  *Bug fixed* and more. Picking one fills the answer in and chooses the
  status that goes with it; both can be changed before *Send*, which posts
  the answer and sets the status in one step. The *Standard replies* page
  changes, adds and removes them; `{name}`, `{title}` and `{product}` in a
  text become the sender's name, the item's title and what it is about.
- **Replies per language**: a standard reply keeps its text in several
  languages (*Language* in its dialog; the dozen that come with the service
  are written in all thirty-one the applications speak). An item shows the language its sender's app
  spoke, and picking a reply fills in the text in that language - the
  English one, with a note, where the reply has none.
- **Mail**: an answer is also mailed to the sender, in their language.
  *Forward by email* mails an item to a colleague, whose answer goes to the
  sender, and marks it *Forwarded to email* with a note of where it went.
- The kinds, statuses and field names shared with UltraFeedback are read
  from that application's catalogue, so they are translated here too.
- **Files**: an item lists what the sender attached, with sizes; *Open*
  shows a picture or a text in the window and *Save* keeps a copy.
- **Merge into another**: the items whose titles resemble this one are
  offered, or a number is typed; votes and followers move, and the item is
  closed as a duplicate.
- **Numbers**: open items, open and assigned to nobody, what came in the
  last seven days; open items by kind, everything by status, and the apps
  and libraries with the most open items.
- **Apps and libraries**: the list the form offers - a name, a description,
  the parts a report can name, who looks after it, and whether it is an
  internal tool or retired; a new app is added here without a new build of
  UltraFeedback.
