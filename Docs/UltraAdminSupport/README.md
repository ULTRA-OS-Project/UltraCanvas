# UltraAdminSupport

## Overview

UltraAdminSupport is where the team of the ULTRA OS project helps people: what
waits for a decision, the questions people asked, and - beside a question - the
account, the purchase or the report it is about, with what can be done. It
ships as `Apps/UltraAdminSupport`, a window built from UltraCanvas elements. It
is an internal tool: it is never in a public package, and the build leaves it
out unless it is asked for (the `admin` group of `.github/ci-apps.json`; in
CMake `BUILD_ULTRAADMINSUPPORT`).

- Version: its own, from the first line of
  [`Docs/UltraAdminSupport/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Helping people*, *Feedback*, *What waits for the operator*), from its version
  0.37.0 on. `--store URL` or `ULTRAADMINSUPPORT_STORE` names another than
  `https://store.ultraos.eu`.
- Files: `settings.json` in the application's data folder (`UltraAdminSupport`
  under the platform's application data root), written for the user alone: the
  portal's address, the session and the email last signed in with. Nothing of a
  person who was helped is kept on the machine. Password and session go to an
  `https://` address or to the machine itself, and nowhere else.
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
| Assigned to me, Help, Error reports, Wishes and proposals, Inquiries | admin, support, moderator, reviewer, programmes; auditor reads |
| Reports | admin, support, moderator, reviewer; auditor reads |
| People | admin, support; auditor reads |
| Orders | admin, support, finance; auditor reads |

Who is an operator, and in which roles, is said on the portal's *Staff* page.

## The window

At the left the parts, in the middle what is in one, at the right what is open.

- **Waiting** - everything that waits for somebody, the longest waiting first,
  by kind: questions to answer, lost second factors to confirm, refunds to
  decide, reports - and what is decided on the portal's pages: releases,
  products, publishers, ads, affiliates, UltraVerify's checks. Those open in the
  browser. The list follows the portal once a minute, and what is new in it is a
  notification on the desktop.
- **The conversations** by kind, with a filter for their state.
- **The search** at the top finds *exactly* an email address, an order, a
  receipt, a licence, a payment provider's transaction, a report or a
  conversation. It is no list of people, and it finds nothing that is only alike.

### A conversation

Who is talking is the first thing beside it, because it decides what may be
done:

| It reads | It means | What can be done for them |
|---|---|---|
| Signed in: the account is known | the question came from the account | everything the roles allow |
| An address that was proved | somebody reads that address | take off a lost second factor, sign out everywhere, refund an order paid for under that address |
| Without an address | nobody is known, or the account is gone | nothing |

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

Error reports, wishes and inquiries have the same triage as UltraFeedback
Admin: status, priority, who has it, the release, merging and forwarding by
mail.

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

## For developers

- `Apps/UltraAdminShared` holds what the team's applications share and links no
  application: `UltraAdminCore` (`core/AdminPortal.h`, the client of
  `/v1/operators/…` and `/v1/support/…`) and the parts of the window
  (`ui/AdminSignIn`, `ui/Conversation`, `ui/Triage`, `ui/ActionDialog`).
  UltraFeedback Admin is built on them too. Its texts are the catalogue
  `UltraAdminShared`, which an application adds with `AddSet`.
- The conversations are `UltraFeedback::AdminClient`'s
  (`Apps/UltraFeedback/core`).
- `UltraAdminPortalClientTests` (`Tests/UltraAdminPortalClientTests.cpp`) asks
  the client against the portal's recorded answers; it is built with the
  application.

## Not in this version

The standard replies, the product list and the numbers are still UltraFeedback
Admin's; that application is retired when they are here. The figures of the
store, of ULTRA OS Cloud and the plans become an application of their own,
UltraAdminAnalytics; until then UltraCloud Admin has the cloud's. ULTRA OS News
Admin, UltraStoreAdmin and UltraAI ServerAdmin stay as they are. Questions
people ask in ChatCube are not here yet.
