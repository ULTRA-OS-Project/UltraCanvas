# UltraFeedback Admin

## Overview

UltraFeedback Admin is the team's side of
[UltraFeedback](../UltraFeedback/README.md): what people sent is looked at,
assigned, answered, merged and moved through its statuses here. It ships as
`Apps/UltraFeedbackAdmin`, a window built from UltraCanvas elements, on
`UltraFeedbackCore` (`AdminClient`, `AdminSettings` in
`Apps/UltraFeedback/core/FeedbackClient.h`). It is an internal tool: the
feedback form does not offer it.

- Version: its own, from the first line of
  [`Docs/UltraFeedbackAdmin/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Feedback*), the `/v1/admin` calls under its `/feedback/`. `--service URL` or `ULTRAFEEDBACK_ADMIN_URL` names
  another; the default is `https://store.ultraos.eu/feedback`.
- Files: `settings.json` in the application's data folder
  (`UltraFeedbackAdmin` under the platform's application data root), written
  for the user alone: the two service addresses, the session and the email
  last signed in with.

## Signing in

With an **operator's account at the UltraStore portal** - the account a
person signs in with everywhere, made an operator there with a role (the
portal's README, *The operator's staff*). The window sends the email and the
password to the portal (`POST /v1/operators/signin`; `--signin-service URL`
or `ULTRAFEEDBACK_ADMIN_SIGNIN_URL` names the portal's root, the default is
`https://store.ultraos.eu`) and keeps the session it answers. An account
with two-factor sign-in is asked for its code - the six digits of the
authenticator app, or a recovery code; the second factor is set up on the
account's own page in a browser. An account that is not an operator's is
refused.

The account's role decides what the window allows, and the service reads
it from the account at every call, so a changed role counts at once:

| Role | May |
|---|---|
| admin, support, moderator, reviewer, programmes | read everything, change an item, answer, write notes, merge, edit the product list |
| auditor | read everything; the controls are shown and switched off |
| finance, analyst, verifier | none of this: the feedback is not a part their roles open |

An operator can have several roles; what one of them allows, they may. Every
operator needs two-factor sign-in, 14 days after they became one: after that
the sign-in here says where it is turned on.

**Questions of people who need help** (*Help*) are not shown here: they are
answered in [UltraAdminSupport](../UltraAdminSupport/README.md), which has
UltraFeedback Admin's triage of reports, wishes and inquiries as well. This
application stays until UltraAdminSupport has its last pages too (the standard
replies, the product list, the numbers).

Instead of an account, the service's **staff token**
(`ULTRASTORE_PORTAL_FEEDBACK_STAFF_TOKEN`, when the portal has one set)
signs in as "The ULTRA OS team" with the admin role - for a script, not for
a person. `ULTRAFEEDBACK_ADMIN_TOKEN` hands either in from the environment.

A session lasts the hours the portal gives it (twelve), and ends before
that when the password changes or the account stops being an operator's;
when it is over the window says so and asks for the sign-in again.

**Sign out** (the account's button in the bar) ends the session at the
portal too (`POST /v1/operators/signout`), so the token is good on no
machine afterwards - not only forgotten here. The window is signed out at
once whatever the portal answers; when the portal cannot be reached it
says that the session lasts there until its hours are over. A window
signed in with the staff token has no session to end: the token is
forgotten on this machine and stays good for the service.

## The window

The side bar:

- **Inbox** - items with the status *New*, the oldest first, with their
  count beside the entry (refreshed once a minute). Saving a status takes an
  item out of it and opens the next.
- **Open** - everything not shipped, delivered, declined or merged, the
  latest activity first.
- **Assigned to me** - the open items whose assignee is the signed-in name.
- **Inquiries** - the open programming inquiries, the oldest first.
- **Everything** - filters for kind, app or library, status and order; the
  search at the top lands here and covers the private items too.
- **Numbers** - open items, open and assigned to nobody, what came in the
  last seven days and the total; open items by kind, everything by status,
  the apps and libraries with the most open items.
- **Apps and libraries** - the list the form's *About* picker offers.

A card shows the item's status at its top right - or its priority, when
that is *High* or *Urgent*.

### An item

- **Triage**: status (the statuses of the item's kind), priority, assignee
  (*Take it* puts the signed-in name in), the release it is meant for (the
  public roadmap shows it), kind, what it is about - every app and library,
  the internal tools too - the part, and *Private*. *Save* sends what
  changed. A kind that changes starts again at *New*; an inquiry is always
  private.
- **The form as it was filled in**, the answers the board never shows
  (system, output, contact, budget) included, and under the title the
  language the sender's app spoke (*Writes in Deutsch*).
- **Files**: what the sender attached, each with its size. *Open* shows a
  picture or a text in the window - nothing of a file is run - and *Save*
  keeps a copy.
- **Conversation**: every change of status with who made it, the sender's
  and the team's messages, and the team's notes, framed more heavily.
  *Send* posts an answer; with *A note for the team* ticked it is read by
  the team alone.
- **Standard replies**: the list above the answer box offers the ready-made
  texts for the item's kind. Picking one fills the answer in and selects,
  in the list beside it, the status that goes with it (*Bug verified* sets
  *Verified*); the text and the status can both be changed before *Send*,
  which posts the answer and sets the status in one step. The sender finds
  both as unread on the item under *My items*. The text filled in is the
  one in the sender's language; where the reply has none, the English one
  is filled in and the window says so.
- **Forward by email**: see *Mail* below.
- **Merge into another**: the items of the same kind whose titles share
  words with this one are offered, or a number is typed. The votes and
  followers move to that item and this one is closed as a duplicate. An
  inquiry is not merged, nor a private item into a public one.

### Standard replies

The page lists every standard reply with the kinds it is offered for and
the status it sets. A reply has a name the team picks it by, the kinds it
is for (none ticked: every kind), the status it sets (or none), and the
text. In the text `{name}` becomes the sender's name, `{title}` the item's
title and `{product}` what it is about.

A reply's text is kept **per language**: *Language* in its dialog switches
between English, which every reply has, and the languages the applications
speak; the line under the text names those written so far, and the page
lists them on each reply. A sender whose language is `de-AT` gets the `de`
text, one whose language has no text the English one. The service starts
with a dozen, written in English and in the thirty other languages the
applications are translated into:

| Reply | For | Sets |
|---|---|---|
| Accepted | every kind | Accepted |
| Bug verified | error reports | Verified |
| Feature will be considered | feature wishes | Under review |
| Proposal will be considered | proposals | Under review |
| Question to the sender | every kind | Questioned |
| Forwarded to email | every kind | Forwarded to email |
| Rejected | every kind | Rejected |
| Planned | reports, wishes, proposals | Planned |
| Work has started | reports, wishes, proposals | In progress |
| Bug fixed | error reports | Shipped |
| Feature released | wishes, proposals | Shipped |
| Inquiry received | inquiries | Accepted |

A reply the team removed does not come back with the next start of the
service, and a text the team wrote itself is never replaced by a shipped
one.

### Mail

An answer sent from the window is also mailed to the sender - in the
language of their item, unless they turned that off in UltraFeedback. A
note for the team is never mailed.

*Forward by email* on an item mails it, with everything its sender wrote,
to a colleague outside the feedback team: an address and a line for them.
The sender's address is the mail's Reply-To, so the colleague's answer goes
to the sender; the item becomes *Forwarded to email* and a note in its
thread says where it went. Both need a mail server set up for the portal
(`ULTRASTORE_PORTAL_SMTP_URL`); without one the window says so.

### Apps and libraries

Each entry has a kind (app, or framework and library), a short name (its id
is `app.<name>` or `lib.<name>` and does not change), the name people know
it by, a description the form shows beside it, the parts a report can name,
a maintainer, and two marks: *internal tool* (not offered in the form) and
*retired* (kept for its old items, not offered for new ones). An app added
here appears in UltraFeedback's form at its next start, without a new build.

## Not in this version

The quote and the stages of an inquiry
beyond its status, new-item notifications on the desktop, saved filters,
and a link from an item to a GitHub issue.
