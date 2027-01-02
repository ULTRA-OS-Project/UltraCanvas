# UltraAdminSupport

## Overview

UltraAdminSupport is where the team of the ULTRA OS project helps people and
decides: what waits for a decision, the questions people asked, and - beside a
question - the account, the purchase or the report it is about, with what can be
done; and the store's publishers, releases and products, ads and affiliates,
payouts and tax, UltraVerify's checks and the audit log. It ships as `Apps/UltraAdminSupport`, a window built from UltraCanvas elements. It
is an internal tool: it is never in a public package, and the build leaves it
out unless it is asked for (the `admin` group of `.github/ci-apps.json`; in
CMake `BUILD_ULTRAADMINSUPPORT`).

- Version: its own, from the first line of
  [`Docs/UltraAdminSupport/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Helping people*, *The desk*, *Feedback*, *What waits for the operator*), from its
  version 0.37.0 on; the desk and the mails need 0.39.0. `--store URL` or
  `ULTRAADMINSUPPORT_STORE` names another than `https://store.ultraos.eu`.
- Files: `settings.json` in the application's data folder (`UltraAdminSupport`
  under the platform's application data root), written for the user alone: the
  portal's address, the session and the email last signed in with. Nothing of a
  person who was helped is kept on the machine, but for a file you save yourself.
  Password and session go to an `https://` address or to the machine itself, and
  nowhere else.
- The design it follows: [`UltraAdminDesignProposal.md`](../Research/UltraAdminDesignProposal.md).

## Signing in

With an operator's account at the portal: the email, the password and the
second factor - the six digits of the authenticator app, or a recovery code.
Every operator needs one. Who has become an operator recently has 14 days to
turn it on, in the browser; after that the sign-in says where. A session lasts
twelve hours and ends at once with a new password, or when an admin ends it.

**The roles decide what is there.** A part the roles do not open is not in the
side bar, and the portal refuses it as well:

| Part | Roles that open it |
|---|---|
| Waiting | every role, each with what is theirs |
| Assigned to me, New, Help, Error reports, Wishes and proposals, Inquiries, Everything | admin, support, moderator, reviewer, programmes; auditor reads |
| Reports | admin, support, moderator, reviewer; auditor reads |
| People | admin, support; auditor reads |
| Orders | admin, support, finance; auditor reads |
| Store | admin and reviewer decide; support and moderator suspend an app and put it back; programmes and auditor read |
| Ads and affiliates | admin, programmes; finance and auditor read |
| Money | admin, finance; auditor reads, and programmes the affiliates' payouts |
| Verification | verifier, and nobody else |
| Audit log | admin, finance, auditor |
| Standard replies, Apps and libraries, Numbers | admin, support, moderator, reviewer, programmes; auditor reads |

Who is an operator, and in which roles, is said on the portal's *Staff* page.

## The window

At the left the parts, in the middle what is in one, at the right what is open.

- **Waiting** - everything that waits for somebody, the longest waiting first,
  by kind: questions to answer, lost second factors to confirm, refunds to
  decide, reports, publishers, releases, products, ads, affiliates and
  UltraVerify's checks. Each opens where it is decided, here in the window. The list
  follows the portal once a minute, and what is new in it is a notification on the
  desktop.
- **The conversations** by kind, with a filter for their state. *New* is what nobody
  has looked at, of every kind, the oldest first, with its count beside the entry;
  saving another status takes one out of it and opens the next. *Everything* has the
  solved and the declined ones too, with filters for kind, app or library and status
  (*Open* is all that is not closed), an order, and a search for **words**: in the
  title, the text, the answers and the team's notes, of private conversations too.
  A second filter shows **the mails** alone, all or those to one mailbox, when the
  portal reads any.
- **Store, Ads and affiliates, Money, Verification, Audit log**: see *The desk* below.
  A part with several lists unfolds when it is pressed.
- **The search** at the top finds *exactly* an email address, an order, a
  receipt, a licence, a payment provider's transaction, a report or a
  conversation. It is no list of people, and it finds nothing that is only alike.
  *Look for these words in the conversations*, under what it found, takes what was
  typed to *Everything*.
- **The feedback service**: the standard replies, the list of apps and libraries,
  and the numbers; see below.

### A conversation

Who is talking is the first thing beside it, because it decides what may be
done:

| It reads | It means | What can be done for them |
|---|---|---|
| Signed in: the account is known | the question came from the account | everything the roles allow |
| An address that was proved | somebody reads that address | take off a lost second factor, sign out everywhere, refund an order paid for under that address |
| Without an address | nobody is known, or the account is gone | nothing |

**A mail** to support@, abuse@, dsa@, privacy@ or security@ is a conversation like
any other. It says which address it came to, and the answer goes out as a mail from
that address. Anybody can write any sender into a mail, so it proves nothing and
nothing is done to an account from it; the answer's last lines say where somebody
proves who they are.

Under it stands what the question is about, as it is now: the order with its
payments, the storage, the account, the app or the decision.

*Send* posts the answer, which the person reads in UltraFeedback and in their
mail; *A note for the team* is read by the team alone. Standard replies fill the
answer in, in the person's language. When a colleague answered while you were
writing, the answer is **not** sent: their text appears, yours is kept, and a
second *Send* sends it. The line at the top says who else has the conversation
open. What a colleague took while you were reading stays theirs until you have
read that.

**An answer you have not sent stays** with its conversation while the
application runs: when you open another one, when the list is read anew, and when
the sign-in ended and you sign in again.

**Every conversation has its triage**: the status (the statuses of its kind), the
priority, who has it (*Take it* puts your name in), the release it is meant for
(the public roadmap shows it), its kind, what it is about - every app and library,
the internal tools too - the part, and *Private*. *Save* sends what changed. A kind
that changes starts again at *New*; an inquiry is always private. Files the person
attached open in the window - nothing of a file is run - and can be saved.

- **Merge into another** offers the conversations of the same kind whose titles
  share words with this one, or takes a number. The votes and followers move there
  and this one is closed as a duplicate. An inquiry is not merged, nor a private one
  into a public one.
- **Forward by email** sends it, with everything its sender wrote, to a colleague
  outside the team, with a line for them. Their answer goes to the sender; the
  conversation becomes *Forwarded to email*, and a note in it says where it went. It
  needs the portal's mail server (`ULTRASTORE_PORTAL_SMTP_URL`), as the mails to the
  senders do.
- Both are for error reports, wishes, proposals and inquiries: a question of
  somebody who needs help stays in one conversation with the team.

### A person

Opened from a conversation, an order or a report, or from the page *People*
with the address and a reason in words. **Every opening is written to the audit
log** with where it came from. The page has the account, what was bought, the
cloud storage (how much, not what), the conversations and what the team did.

- **Sign out everywhere** ends every browser, application and service.
- **Write to them...** begins a conversation.
- **Storage**: stopped and allowed again - a stopped account stores nothing new
  and loses nothing -, or an amount of its own until a day.
- **A lost second factor**: see below.

There is no way here to set a password, change an address or open a file.

### Money back

*Give money back...* asks for the amount, whether the licence goes with it, a note
and the code of your own second factor. `support` gives back up to the portal's
limit - 50 euros on one order, everything before counted; of an order they paid
for themselves nothing. Above it the same dialog **asks for** the refund; an
operator with the role `finance` or `admin` finds it under *Waiting*, reads what
becomes of the licence, and makes it with exactly that amount, or declines it
with a line that says why. Nobody decides on their own request.

The dialog stays open until the store has answered. When the answer is lost on
the way, the next try does not give the money back twice: it says what became of
the first.

### A lost second factor

1. *Second factor lost...* on the person's page, opened from the conversation in
   which they wrote, asks for it.
2. Another operator finds it under *Waiting*, reads the conversation and
   confirms it with their own code.
3. The person is told by mail, in every signed-in browser and in UltraFeedback.
   For 72 hours they can say *That was not me*, and it is over.
4. Then it is off. They still need their password.

*Stop it...* ends it at any moment before.

### Reports

What was reported, by whom, and what it is about as it stands now. *Resolved...*
and *Dismiss...* take a line that the reporter reads. From here an app is suspended
or reinstated, a review removed or restored, and - over the list - a shared file
stopped by its link.

### The desk

What the team decides beside people's questions. Each part has lists, with filters
and a search where there is much; an entry opens at the right with everything there
is to know, and above it the buttons for what your roles may do with it *as it is
now*. What a button asks for is filled in in a dialog, which says before what will
happen - who is told by mail, or that no money moves. Where a colleague decided
meanwhile, or a merchant changed the product or the ad you look at, nothing is done and
you are told. A name drawn as a
link opens the page it stands for, and *Back* returns.

| Part | Lists | What is done there |
|---|---|---|
| Store | Publishers, App releases, Shop products, Apps | approve, ask for changes, refuse, suspend and reinstate; publish the catalog; look at new products first or not; the editor's picks. A release shows its checks, pictures and files, and its build can be saved to try it |
| Ads and affiliates | Affiliates, Merchants' reports, Ads to confirm, Campaigns, Places for ads, Advertising policy, Ad settings | activate an affiliate, change a share, block, ban and lift, settle a ban, make a payout; confirm, change or refuse an ad; stop a campaign, credit a click, grant a voucher; open places for ads; write the policy's next version; change a price or a limit |
| Money | Publisher payouts, Affiliate payouts, Tax | make the payouts that are due, mark one as paid after the transfer, pay an affiliate through Skrill (asks for your second factor); a VAT rate, a quarter's figures, and the same as a CSV file |
| Verification | Checks, Organisations | look an entry up in the register and write it down, print the letter, set a call, say what the document or the call showed, ask the applicant, confirm or refuse; take a confirmation back |
| Audit log | | everything that was done, by whom and when; by part, and searched |

The portal's pages in the browser do the same, by the same rules: what one of them
decided is decided for the other.

**Verification** shows a checked person's name and day of birth, what was noted about
a call and the papers somebody sent only after they are opened, and **every opening is
written to the audit log**. What was opened is gone with the next page. A paper opens in
the window and can be saved; delete the copy when you have read it.

**The letter** has a code in it that is never shown again. It is drawn as it is
printed, on A4, and *Print...* sends it to a printer. Closing it unprinted asks once
more: another letter takes another code. Nothing of it is written to the disk.

### Standard replies

The texts that fill an answer in with one click, each with the status that goes with
it. A reply has a name the team picks it by, the kinds it is for, the status it sets
(or none) and its text. In the text `{name}` becomes the sender's name, `{title}` the
conversation's title and `{product}` what it is about.

- **Kinds.** With none ticked it is offered for everything but *Help*, whose
  statuses are its own; a reply for questions has *Help* ticked.
- **Languages.** *Language* in its dialog switches between English, which every
  reply has, and the languages the applications speak; the line under the text names
  those written so far. A sender whose language is `de-AT` gets the `de` text, one
  whose language has no text the English one.
- ***Offer it to people whose question has the same words, before they send it***
  shows a reply for *Help* in UltraFeedback and on the help page while somebody
  types, so that some questions need not be sent. It can be ticked only with *Help*,
  and such a text has nothing to fill in.
- *Remove* is pressed twice. A reply that was sent before stays where it was sent.
- The service starts with replies in all the languages of the applications. One the
  team removed does not come back with the next start, and a text the team wrote
  itself is never replaced by a shipped one.

### Apps and libraries

What the feedback form's *About* list offers. Each entry has a kind (app, or
framework and library), a short name (its id is `app.<name>` or `lib.<name>` and does
not change), the name people know it by, a description, the parts a report can name, a
maintainer, and two marks: *internal tool* (not offered in the form) and *retired*
(kept for its old items, not offered for new ones). An app added here appears in
UltraFeedback's form at its next start, without a new build.

### Numbers

What is open and what of it is assigned to nobody, what came in the last seven days,
and the total; what is open by kind, everything by status, and the apps and libraries
with the most open items.

## For developers

- `Apps/UltraAdminShared` holds what the team's applications share and links no
  application: `UltraAdminCore` (`core/AdminPortal.h`, the client of
  `/v1/operators/…`, `/v1/support/…` and `/v1/desk/…`) and the parts of the window
  (`ui/AdminSignIn`, `ui/Conversation`, `ui/Triage`, `ui/ActionDialog`).
  Its texts are the catalogue `UltraAdminShared`, which an application adds with
  `AddSet`.
- The conversations, the standard replies, the products and the numbers are
  `UltraFeedback::AdminClient`'s (`Apps/UltraFeedback/core`).
- **The desk is described by the portal**: lists, pages, buttons and the fields of a
  dialog come as JSON (`ui/SupportDesk.cpp`, `ui/DeskPage.cpp`), so that a new page or
  act there needs no new application. Its words come as names, in English, and the
  application has them in its languages: `ui/DeskTexts.cpp` is written by
  `manage.py desk_texts` in `Server/UltraStorePortal` and not by hand. A word it does
  not know yet is shown in English. What people wrote is never translated.
- A script signs in to the feedback service without an account: with its staff token
  (`ULTRASTORE_PORTAL_FEEDBACK_STAFF_TOKEN`, when the portal has one set), as "The
  ULTRA OS team". The application does not take it.
- `UltraAdminPortalClientTests` (`Tests/UltraAdminPortalClientTests.cpp`) asks
  the client against the portal's recorded answers; it is built with the
  application.

## Not in this version

*Operator pages...* leads to the browser for what is no decision about somebody: who is
an operator and in which roles, the news, the cloud storage's offers and figures. The
figures of the store, of ULTRA OS Cloud and the plans become an application of their own, UltraAdminAnalytics;
until then UltraCloud Admin has the cloud's. ULTRA OS News Admin, UltraStoreAdmin and
UltraAI ServerAdmin stay as they are. Questions people ask in ChatCube are not here
yet.

**UltraFeedback Admin**, which had the conversations before, is retired. Not taken
over are:

- an address of the feedback service of its own (`--service`, `--signin-service`,
  `ULTRAFEEDBACK_ADMIN_URL`, `ULTRAFEEDBACK_ADMIN_SIGNIN_URL`): it is always the
  portal's, under `/feedback`;
- signing in with the service's staff token (`ULTRAFEEDBACK_ADMIN_TOKEN`);
- its list *Open*, which is *Everything* with the status *Open* and the latest
  activity first.

**Delete what it left on a machine**: `UltraFeedbackAdmin/settings.json` in the
application data folder. It holds the last session, which ends after twelve hours - or
the staff token, when somebody signed in with that. The token does not end by itself
and opens the whole feedback service: where it was used so, give the portal a new one
(`ULTRASTORE_PORTAL_FEEDBACK_STAFF_TOKEN`).
