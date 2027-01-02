# UltraAdminSupport and UltraAdminAnalytics — one place to act, one place to look (Investigation and Proposal)

**Date:** 2027-01-01
**Status:** Phases 1 and 2 are built (2027-01-01 and 2027-01-02, portal 0.37.0 and
0.39.0, and [UltraAdminSupport](../UltraAdminSupport/README.md)); phases 3 and 4 are
proposed. The owner accepted every recommended answer of §11. How it works and
is set up: the portal's
[README, *The operator's staff*](../../Server/UltraStorePortal/README.md).
Where it differs from this text: §14 and §15.
**Scope:** two applications for the team. **UltraAdminSupport** holds every
action that helps, answers or protects somebody using ULTRA OS.
**UltraAdminAnalytics** shows how cloud storage, the plans and the store are
doing. Each operator sees the parts their roles open, in both.

This document follows the shape of the other investigations in this directory
([`UltraVerifyDesignProposal.md`](UltraVerifyDesignProposal.md)). What it says
about the repository was read in the tree on this date. §9 is a list of
questions for a lawyer, not legal advice.

---

## 1. Recommendation

**Build UltraAdminSupport around two things: one queue of everything that
waits, and one conversation with each person who needs help. Let the store
portal decide who sees what, area by area. Carry the conversations in
UltraFeedback first, because it can do nearly all of it today; add ChatCube
later as a second door to the same conversation. Turn UltraCloud Admin into
UltraAdminAnalytics.**

| Decision | Reason |
|---|---|
| Two applications, one server (§5) | Who answers people and who reads figures are different jobs with different access. Both need the same sign-in, roles and audit log, and the portal has all three. |
| Roles opened by area, for reading too (§6) | Today every operator reads every page, whatever the role. Somebody who answers questions should not see payouts, and somebody who reads figures should not see names. |
| The server decides, the app follows (§6.2) | A menu that hides a page protects nothing. The portal refuses what a role does not open, so the app, the web pages and a script all get the same answer. |
| UltraFeedback first (§7.1) | It already has private threads, files, unread marks, mail in the person's language and standard replies in 31 languages. One new kind of item is missing. |
| ChatCube second, and into the same conversation (§7.2) | It has no official contact, its IDs are not tied to ULTRA accounts, and the relay cannot read a message. All three can be solved, but not quickly. |
| A way in for people who cannot sign in (§7.3) | Whoever lost their sign-in needs help most urgently and cannot ask for it: UltraFeedback needs a sign-in to send anything. Today only the mailbox is left. |
| Two people for what cannot be undone (§6.4) | Talking a helpful person into it is a well-known way to steal an account. |
| Plans and prices change in UltraAdminAnalytics (§8.2) | They are decided while looking at the figures, and they are not support. It is the one thing that app changes. |

**Do not** give either application the catalog's signing key, show UltraVerify's
sealed data to support, measure individual staff members, or let an assistant
answer people by itself.

---

## 2. The request, made precise

| Asked | Read as |
|---|---|
| "a central UltraAdminSupport app" | One application for the team with one sign-in. It replaces UltraFeedback Admin and the operator's pages for daily work. |
| "covers all actions that need support action" | Everything done **for or about one person, order, app or publisher**: answering, refunding, stopping, deciding, restoring. §3 lists them. |
| "Analysing of cloud storage or Plan performance is another app" | Everything read **about many at once**: sums, courses over time, costs. No names. |
| "different roles that can show different parts of that interface" (the message before) | The roles open areas. An area that is not opened is not in the menu, and the server refuses it. |
| "use the UltraFeedback app to communicate directly with users or by ChatCube" | One conversation, several doors. The team answers in one place, whichever door the person used. |

**The line between the two apps:** if it concerns *one* somebody, it is support.
If it concerns *how many* or *how much*, it is analytics.

**In neither app:** signing the store's own catalog (UltraStoreAdmin keeps the
key on its machine), writing news (ULTRA OS News Admin), the AI servers
(UltraAI ServerAdmin) and databases (UltraDBAdmin). §11, question 9 asks about
them.

### 2.1 Worked examples

| # | What happens | What the team does |
|---|---|---|
| 1 | Anna bought an app twice by mistake and asks for the money back in UltraFeedback. Her two orders are attached | Support sees both orders beside her message, refunds one and answers. Anna reads both in the app and by mail |
| 2 | Ben lost his phone and his recovery codes. He cannot sign in | He writes on the help page. Support starts the removal of his second factor; a second operator confirms. Ben is told by mail and can stop it. After three days it is done (§6.4) |
| 3 | Somebody pretending to be Ben does the same | The real Ben gets the mail and presses *That was not me*. Nothing changes, and the conversation is marked |
| 4 | An account keeps files that were reported | Support stops the shared file and begins a conversation with the owner, who can answer |
| 5 | A publisher's release is refused and the publisher asks why | The question is attached to the release. The reviewer who decided answers; support does not need to know |
| 6 | Cem writes to *ULTRA OS Support* in ChatCube | The message stands in the same queue. The app says *by ChatCube, no account known* until Cem connects it |
| 7 | A message in a ChatCube group is reported | The report stands in the queue of whoever moderates ChatCube. Today it is read on the server's command line |
| 8 | Dana, who only answers questions, looks for an order's payout | There is no such page in Dana's menu, and the server answers 403 if asked |
| 9 | Eli opens the 100 GB plan in UltraAdminAnalytics | How many bought it, renewed and left, what it brought in and cost. No names |
| 10 | Eli has no right to change prices | The price is shown; *Change...* is not there |

---

## 3. What exists today

There is **no single interface**. Support work is spread over seven places with
four ways of signing in:

| Place | What is done there | Signs in with |
|---|---|---|
| The operator's pages, `/operator/` | reports, apps, reviews, orders, publishers, affiliates, ads, storage accounts, UltraVerify, audit log | the operator's account |
| UltraFeedback Admin | the conversations | the same account, in the app |
| UltraCloud Admin | what storage earns and costs, plans, hosters' prices | the same account, in the app |
| The portal's Django site, `/admin/` | who is an operator and with what role; removing a lost second factor | a superuser's account |
| The ChatCube relay's command line (`deploy/moderate.sh`) | reports about ChatCube people and groups, blocking | a login on the server |
| The AI pool's `/manage` | approving and suspending donors and institutions | a token of its own |
| The mailbox support@ultraos.eu | everything else | outside the system |

### 3.1 Every support action, and what the app needs for it

*Call* means that the portal already has a JSON call the application can use.
*Page* means the action exists only as a web page, so the call has to be
written; the function behind it can stay as it is.

| Action | Today | Area (§6.1) |
|---|---|---|
| Answer, add a note, set a status, merge, forward by mail, standard replies | call | Conversations |
| Begin a conversation with somebody | **not there**: only the person can begin one | Conversations |
| Decide a report about an app, publisher, ad or review | page | Reports |
| Take a review off, put it back | page | Reports |
| Suspend an app, reinstate it | page | Reports |
| Stop a shared file; stop an account's storage, allow it again | page | Reports |
| Give one account its own amount of storage | page | People, and `money.manage` as today |
| Remove a lost second factor | Django site, by a superuser alone | People |
| See somebody's purchases, storage and open conversations together | **not there** | People |
| Refund an order, end its recurring payment | page | Orders |
| Decide a publisher, a release, a product; the editor's picks | page | Store |
| Decide an affiliate, a sanction, an ad; stop advertising; credits | page | Programmes |
| Payouts, tax rates | page | Money |
| Decide an identity check | page | Verification |
| Decide a report about a ChatCube person or group; block, unblock | command line on the relay's server | ChatCube |
| Make somebody an operator, set the role | Django site, by a superuser alone | Staff |

### 3.2 What is in the way

1. **Every operator reads everything.** `operator_required(to=...)` guards
   changes only: any page opens for any role, and the menu is the same for
   everybody (`web/utils.py`, `templates/operator/base.html`).
2. **An operator without a role is an administrator.** Forgetting the role
   gives the most rights there are.
3. **One role per person.** Somebody who answers questions *and* reviews apps
   needs a role made for that pair, or is made an administrator.
4. **The second factor is not required**, except for the verifier. The portal's
   README names this as open.
5. **The queue is incomplete.** `waiting.py` gathers ads, releases, products,
   publishers, affiliates, checks and reports. Conversations, ChatCube's reports
   and the AI pool's applications are not in it.
6. **Nobody can be helped as a person.** An order, a storage account and a
   conversation of the same person are three searches on three pages.
7. **Whoever cannot sign in has only the mailbox.** The drafts of ChatCube's
   terms also name abuse@, privacy@, security@ and dsa@ as mailboxes that have to
   be read (`Docs/Legal/Terms/README.md`). Nothing in the system reads them.
8. **Three applications sign operators in with three pieces of code**:
   UltraFeedback Admin, UltraCloud Admin and UltraStoreAdmin's *Waiting for you*.

---

## 4. What can carry a conversation

| | UltraFeedback | ChatCube |
|---|---|---|
| Private between a person and the team | yes: an *inquiry* always is | yes, sealed from device to device |
| The team knows whose account it is | yes, by the sign-in | **no**: a ChatCube ID is a key made on the person's device. The one call that names both (`POST /v1/chatcube/plan-pass`) keeps nothing |
| Several people of the team answer | yes, with notes, an assignee and a status | **no**: an ID belongs to one owner, on at most six devices |
| An official contact | the app itself | **none**. Anybody can call themselves *ULTRA OS Support* |
| The person's language | known; replies in 31 languages | not known |
| Files | yes | yes |
| Tells the person about an answer | in the app, on the desktop, by mail | at once, on the phone too |
| Works without an ULTRA account | no | yes |
| Kept for the next colleague | yes, in the database | on devices only; the relay cannot read it |
| A program can take part | yes, JSON | there is no interface for bots, but `chatcube-peer`, the command-line client, already signs in, accepts requests, sends and receives |

UltraFeedback lacks a kind for help, a link to what it is about, and the
team's way to begin. ChatCube lacks everything a team needs, and has what
people like: it is quick, and it is on the phone.

---

## 5. Two applications on one server

```
  UltraFeedback ──┐                                    ┌── UltraAdminSupport
  Help page ──────┤                                    │     acts, by area
  ChatCube ── bridge (phase 4) ──►  store portal  ◄────┤
  Mailboxes ──────┘                 accounts, roles,   └── UltraAdminAnalytics
                                    conversations,           reads; plans and
                                    audit log                prices by role
                                        │
                                        └── a signed pass ──► ChatCube relay
```

- **Both are UltraCanvas applications**, `Apps/UltraAdminSupport` and
  `Apps/UltraAdminAnalytics`, for Linux, Windows and macOS. They share one
  library for the sign-in, the session and the calls
  (`Apps/UltraAdminShared`), which replaces the three pieces of code of §3.2.
- **They belong to the `admin` group** of `.github/ci-apps.json`: built when a
  pull request carries `ci:admin`, and never in a public package.
- **UltraFeedback Admin becomes the *Conversations* area.** Its window is moved,
  not written again, and the application is retired when the area can do all of
  it. (Done on 2027-01-01.)
- **UltraCloud Admin becomes UltraAdminAnalytics** in the same way.
- **The operator's web pages stay** as the way in from a machine without the
  application. They get the same roles, because the check is in the server.
- **The ChatCube relay stays a server of its own.** The application gets a
  short-lived signed pass from the portal and shows it to the relay. The relay
  already checks such passes of the portal's for paid plans
  (`chatcube_relay/plans.py`), so no new secret is shared.

---

## 6. Roles that open parts

### 6.1 Areas

An area is opened for **reading**, or for reading and **changing**.

| Area | Holds | App |
|---|---|---|
| Conversations | the questions, error reports, wishes and inquiries | Support |
| People | one account: its sign-in, purchases, storage, conversations | Support |
| Orders | one order: payments, refund, licence, parcel | Support |
| Reports | reported apps, reviews, ads, shared files; stopping them | Support |
| Store | publishers, releases, products, the editor's picks, publishing | Support |
| Programmes | affiliates and advertising | Support |
| Verification | UltraVerify's checks | Support |
| ChatCube | reported people and groups; blocking | Support |
| Money | payouts, tax rates | Support |
| Staff | operators, roles, sessions | Support |
| Audit log | who did what, when | Support |
| Figures | everything in UltraAdminAnalytics | Analytics |
| Plans and prices | storage offers, hosters' prices | Analytics |

### 6.2 Roles

`●` reads and changes, `○` reads, empty: not there at all.

| | Conversations | People | Orders | Reports | Store | Programmes | Verification | ChatCube | Money | Staff | Audit | Figures | Plans |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **support** | ● | ● | ● up to a limit | ● | ○ | | | | | | | | |
| **moderator** *(new)* | ● | | | ● | ○ | | | ● | | | | | |
| **reviewer** | ● | | | ○ | ● | | | | | | | | |
| **programmes** *(new)* | ● | | | | ○ | ● | | | | | | ○ | |
| **finance** *(new)* | | | ● | | | ○ | | | ● | | ○ | ○ | ● |
| **analyst** *(new)* | | | | | | | | | | | | ○ | ○ |
| **verifier** | | | | | | | ● | | | | | | |
| **auditor** | ○ | ○ | ○ | ○ | ○ | ○ | | ○ | ○ | ○ | ○ | ○ | ○ |
| **admin** | ● | ● | ● | ● | ● | ● | | ● | ● | ● | ○ | ○ | ● |

- **A person can have several roles**, and gets what any of them opens.
- **A person without a role opens nothing.** Operators who have none today are
  written down as `admin` when the change is installed, so nobody is locked out.
- **Nobody reads the verifier's area by being an administrator.** That is how
  UltraVerify works today, and it stays.
- **Nobody changes their own roles**, and the last administrator cannot be
  removed.
- **The names of today's permissions stay** (`reports.handle`,
  `money.manage`, ...). New ones are added for reading (`orders.read`, ...), so
  the existing code and the existing applications go on working.

**What makes it hold:** every operator page and every call names its area. A
test walks through all of them and fails for one that names none. So a page
somebody adds next year cannot be open to everybody by accident.

### 6.3 Signing in

- **Every operator needs the second factor.** From the day this is switched on
  there are 14 days to set it up; the application and the pages say so at every
  sign-in. After that the account opens one page: the one where it is set up.
- **One sign-in for both applications** on a machine, kept as today for the
  user alone and good for twelve hours. What cannot be undone asks for the code
  again.
- **A page *Staff*** replaces the Django site for daily work: invite, give and
  take roles, see where somebody is signed in, end it. The Django site stays for
  emergencies.

### 6.4 What needs more than one click

| Action | Protection |
|---|---|
| Removing a second factor | One operator starts it, another confirms. The person is told by mail, and in every browser and application where the account is still signed in - a thief may have the mailbox as well - and has **72 hours** to stop it with one click. The password is still needed afterwards |
| Changing the address of an account somebody lost | Not offered. It would hand over the account to whoever convinces support |
| A refund above the role's limit | Support asks, `finance` or `admin` decides; it stands in their queue. The limit is a setting, 50 euros to start with |
| Blocking a ChatCube ID, suspending an app | A reason is required. The person reads it and can answer in a conversation |
| Setting somebody's password, opening their private files, reading a ChatCube chat between people | Nobody can. Support never asks for a password or a code, and the form says so |

### 6.5 Who looked at whom

- **A person's page is opened from something**: a conversation, a report, an
  order. Without one, the application asks for a reason.
- **Each opening is in the audit log**, with what it was opened from. Today the
  log holds changes, and openings only for UltraVerify's sealed data.
- **There is no list of all people.** The search finds an exact email address,
  an order, receipt or licence number.
- **Names of operators:** people read today the name an operator's account has.
  The Staff page adds *Name shown to people*, for example "Dana, ULTRA OS".

---

## 7. Talking to people

One **conversation** is one item of the feedback service, whichever door it came
through. That service is part of the portal already, so this is no new server.

### 7.1 UltraFeedback — phase 1

- **A fifth kind, *Help*** (`support`), beside error, wish, proposal and
  inquiry. Like an inquiry it is always private and never on the board.
- **Its statuses:** *New*, *In progress*, *Waiting for you*, *Solved*. An
  answer by the person opens a solved one again for 30 days; afterwards it is a
  new one that names the old.
- **What it is about** is picked, not typed: one of my purchases, my cloud
  storage, my account, an app I publish, a decision I got. Support sees it
  beside the message.
- **The team can begin one**, for example when storage is stopped. The person
  finds it under *My items* and in their mail.
- **From everywhere:** *Get help* on a purchase, on the account's page and on a
  decision opens UltraFeedback with the right thing attached. The command-line
  options for that exist (`--kind`, `--product`); `--about order:<id>` is new.
- **Before sending**, the form shows answers that fit the question. They come
  from standard replies marked *may be shown*, so that is no second collection
  of texts.
- **Older versions of UltraFeedback** know four kinds. The service sends them a
  *Help* item only when they ask for that kind.

### 7.2 ChatCube — phase 4

What it takes, in the order it has to happen:

1. **An official contact.** One ID, *ULTRA OS Support*. ChatCube carries the
   ID's key in its program and shows a mark for that one alone, and *Help >
   Write to ULTRA OS* opens it. A name proves nothing, because anybody can take
   it.
2. **A bridge.** A small program on the portal's server holds the contact's key,
   accepts requests, and puts each message into a conversation; an answer in
   UltraAdminSupport goes back as a message. `chatcube-peer` shows that a program
   can do this with the code there is.
3. **Whose account it is.** Nobody is asked to type an email address. In
   UltraFeedback or on the account's page, *Continue in ChatCube* shows a code;
   sent to the contact, it ties this ID to this conversation. Until then support
   answers general questions and **does nothing to an account**.
4. **Honest words.** ChatCube says that nobody can read a chat on the way. That
   stays true, but this chat ends at the team, which keeps it like any other
   conversation. The chat's first line says so, and the privacy declaration has
   to.

It is the **person's choice**: support does not write first to somebody's
ChatCube.

*Considered and not recommended:* letting team members add people from their own
ChatCube. The next colleague would not see what was said, and nothing would be
left when somebody leaves the team.

### 7.3 Without a sign-in — phase 1 and 2

- **A help page** at the store, `/help/`. Somebody who cannot sign in gives an
  email address, confirms it by the link that is mailed there, and writes. The
  conversation has an address of its own, as an order has today. Support sees
  that the address was confirmed and that the person was not signed in. The page
  answers the same whether or not there is an account with that address, and the
  limits of the sign-in pages (`accounts/shield.py`) keep floods out.
- **The mailboxes** (phase 2). support@, abuse@, dsa@, privacy@ and security@
  are read by the portal every few minutes, and each mail becomes a conversation
  in the right queue. An answer goes out as mail. A sender's address in a mail
  proves nothing, so a conversation by mail allows no action on an account.

### 7.4 Who said it, and what may be done then

| Came through | Support knows | May be done to the account |
|---|---|---|
| UltraFeedback, signed in | the account | everything the role allows |
| ChatCube, connected by code | the account | the same |
| Help page, address confirmed | that somebody reads this address | a lost sign-in (§6.4); questions about an order bought under this address |
| ChatCube without a code, a mail | nothing | nothing; the answer says how to go on |

The application shows this above every conversation, and the server enforces it.

---

## 8. The two windows

### 8.1 UltraAdminSupport

```
┌──────────────────────────────────────────────────────────────────────────────┐
│ UltraAdminSupport                [ order, email, number...      ]   Dana  ▾  │
├────────────────┬─────────────────────────────────┬───────────────────────────┤
│ Waiting     14 │ Yours and nobody's   Oldest ▾   │ Bought twice by mistake   │
│ Mine         3 │                                 │ Help · New · Deutsch      │
│                │ ● Lost my phone                 │ Signed in: account known  │
│ CONVERSATIONS  │   Help · help page · 2 days     │ ───────────────────────── │
│ Help         6 │ ● Bought twice by mistake       │ Anna, 14:02               │
│ Error reports  │   Help · order · 3 hours        │ I pressed Buy twice ...   │
│ Wishes         │ ● Report: app "FastClean"       │                           │
│ Inquiries    1 │   Reports · 5 hours             │ [Standard reply ▾]        │
│                │ ● Refund of 89 euros            │ [                       ] │
│ Reports      4 │   asked by Dana · finance       │ [ ] Note for the team     │
│ People         │                                 │              [Send ▾]     │
│ Orders         │                                 ├───────────────────────────┤
│ Store          │                                 │ ABOUT                     │
│                │                                 │ Order 7F3A · 12.90 EUR    │
│                │                                 │ paid today 13:58          │
│                │                                 │ [Refund...]  [Open]       │
└────────────────┴─────────────────────────────────┴───────────────────────────┘
```

- **Waiting** is the first page: everything the signed-in person may decide,
  the longest waiting first, whatever its kind. It extends `waiting.py`, which
  the web pages and UltraStoreAdmin use already.
- **What a conversation is about stands beside it**, with the actions the role
  opens. Most questions are answered without leaving the page.
- **A person's page** shows the account (since when, address confirmed, second
  factor on or off), purchases, storage, conversations, what was decided and by
  whom. Each block is there only if its area is open.
- **Two people do not answer at once:** who has a conversation open is shown,
  and a second answer asks first.
- **A notification** on the desktop for what is new in one's own queue.

### 8.2 UltraAdminAnalytics

| Page | Shows | The data |
|---|---|---|
| Overview | the month in eight figures, each against the month before | from the pages below |
| Cloud storage | used, sold, accounts, costs by hoster, what is left | **there**: UltraCloud Admin's dashboard, moved |
| Plans | for each plan: bought, renewed, cancelled, what it brought in, cost and left; how long people stay | orders and payments are there. **Missing:** the day somebody cancelled. The order keeps the state and a note in words, so the day can be counted from the installation on |
| Sales | income, refunds, VAT, the store's share; by country, app and kind | there as single payments; the sums have to be written |
| Advertising | shown, clicks, spent, what came of it | there, counted by the day |
| Affiliates | clicks, sales, commission, payouts | there, counted by the day |
| Downloads and accounts | new accounts, downloads, by the day | downloads are kept as one total. **Missing:** the count by the day |
| Support | how many came in and were solved, how long a first answer took, which apps and reasons | there, from the entries of the conversations |

- **No names and no single accounts.** No filter leads down to a person, and the
  server sends sums only. *Accounts that are nearly full* is a list of people,
  so it moves to UltraAdminSupport.
- **Support's figures are the team's**, never one operator's.
- **Saved as a spreadsheet or a PDF**, through the file dialogs every
  application uses.
- **Plans and prices** are UltraCloud Admin's pages, moved. They need
  `money.manage`, as today; the role `analyst` sees them without the buttons.

---

## 9. Questions for a lawyer

| # | Question | Needed before |
|---|---|---|
| L1 | How long is a help conversation kept after it is solved? *Proposed:* two years, then only what the figures need | phase 1 |
| L2 | Is it enough that a privacy declaration for the portal and its support names who reads what, and that an opening of an account is logged? | phase 1 |
| L3 | What do a stopped app, review, shared file or account owe the person: reasons, a way to object, a deadline (Digital Services Act)? | phase 2 |
| L4 | Recording what staff open and do: what has to be agreed with them, and with a works council if there is one? | phase 1 |
| L5 | ChatCube's texts when the other side is the company: what has to be said, and where? | phase 4 |
| L6 | May support staff work from outside the EU? | before anybody does |

---

## 10. Phases

Each phase can be used without the next. The commits of a phase are one pull
request.

| Phase | Contents | What it is good for |
|---|---|---|
| **1. Roles and conversations** | The areas and roles of §6 in the portal, web pages included; second factor for every operator; the Staff page. UltraAdminSupport with *Waiting*, *Conversations*, *People*, *Orders* and *Reports*. *Help* in UltraFeedback; the help page | One place for support; everybody sees their part. Other kinds of waiting work are listed and open in the browser |
| **2. Everything else that is decided** | *Store*, *Programmes*, *Money*, *Verification* and *Audit log* in the app; the mailboxes. UltraFeedback Admin is retired. **Built** (§15) | The browser is no longer needed |
| **3. UltraAdminAnalytics** | The pages of §8.2; the days somebody cancelled or downloaded are counted from here on. UltraCloud Admin is retired | Plans can be judged by more than today's state |
| **4. ChatCube** | Reports and blocking in the app; the official contact, the bridge, the code | The second door, and no command line for reports |

- **Phase 3 needs only the roles of phase 1** and can come before phase 2.
- **Count early.** The two missing counts of §8.2 are small, and every day
  without them is lost. They should go into phase 1, even if nobody reads them
  before phase 3.
- **The first half of phase 4** — reports and blocking — does not depend on the
  second and can be taken earlier if ChatCube gets many.

---

## 11. Decisions for the owner

| # | Question | Recommended |
|---|---|---|
| 1 | Applications, web pages, or both? | The two applications, as asked. The operator's pages stay as they are and get the same roles |
| 2 | Are the roles of §6.2 the right ones? | Yes. `support`, `reviewer`, `verifier`, `auditor` and `admin` exist; `moderator`, `programmes`, `finance` and `analyst` are new |
| 3 | The second factor for every operator? | Yes, with 14 days to set it up |
| 4 | May support refund? | Yes, up to 50 euros an order. Above that `finance` or `admin` decides |
| 5 | Removing a lost second factor: two operators and 72 hours? | Yes. It is slow for the honest person, and the only thing that stops the dishonest one |
| 6 | Where are plans and prices changed? | In UltraAdminAnalytics, by who has `money.manage` |
| 7 | What does *Plan performance* cover? | The plans of cloud storage first; the same page then takes every subscription the store sells |
| 8 | UltraFeedback or ChatCube first? | UltraFeedback. ChatCube in phase 4, into the same conversation |
| 9 | What happens to News Admin, UltraStoreAdmin and UltraAI ServerAdmin? | They stay. The AI pool's applications join the queue of phase 2, if the pool learns to accept the portal's sign-in |
| 10 | May an assistant help? | Later, and only with a draft the operator reads and sends. Nothing is sent or decided by itself. An AI server of our own, so that no conversation leaves it |

---

## 12. Acceptance tests

**Roles**

1. For every role and every area: the page and the call open, or answer 403, as
   §6.2 says. A new page without an area makes the test fail.
2. An operator with two roles opens what both open, and nothing more.
3. An operator without a role opens nothing. Whoever had no role before the
   installation is an administrator after it, and the log says so.
4. An operator without the second factor reaches only the page where it is set
   up, once the 14 days are over.
5. An administrator does not open a checked person's name, birthday or document.

**Conversations**

6. A *Help* item is never on the board, in a search or in a vote, for anybody
   but its person and the team.
7. An operator reads beside it the order it is about, and nothing of it if
   *Orders* is closed for them.
8. An UltraFeedback of the version before this one still shows *My items*
   without an error.
9. A note for the team never reaches the person: not in the app, not by mail,
   not through ChatCube.
10. A conversation by mail or by a ChatCube that is not connected offers no
    action on an account, and the server refuses one.

**What cannot be undone**

11. One operator alone cannot remove a second factor, not with two roles and not
    by two calls at the same moment.
12. *That was not me* stops the removal at any moment within the 72 hours, and a
    second try the same day warns the operators.
13. A refund above the limit is not made by a changed request to the server.
14. Opening a person's page is in the audit log, with what it was opened from.

**Figures**

15. No answer to UltraAdminAnalytics holds a name, an email address, or the
    number of an account or an order.
16. Its storage figures are the same as UltraCloud Admin's for the same days.

**ChatCube**

17. An ID that calls itself *ULTRA OS Support* has no mark.
18. A code connects one ID with one conversation, once, and ends after ten
    minutes.
19. The bridge restarts without losing a message or sending one twice.

---

## 13. What was not checked

- **How much there is to do.** No figures about questions, reports or refunds
  were available, so the order of the phases rests on what is missing, not on
  what is frequent.
- **The mailboxes.** Whether support@ultraos.eu is read, by whom and with which
  program is not in the repository. Nor is who keeps them: the portal reads them over
  IMAP with a password (§15), which a service that takes nothing but OAuth refuses.
- **The ChatCube bridge.** `chatcube-peer` was read, not run for this. Its use
  for many conversations at once, over weeks, is untried.
- **The law.** §9 holds questions, not answers.
- **Other work on the same files:**
  [pull request 1785](https://github.com/ULTRA-OS-Project/UltraCanvas/pull/1785)
  changes the heads of UltraCloud Admin's files. Phase 3 should begin after it is
  merged.

---

## 14. Phase 1 as built

What was decided while building, where this document said nothing or something
else:

- **One sign-in on a machine** holds for UltraAdminSupport, which took UltraFeedback
  Admin's place.
  UltraCloud Admin, ULTRA OS News Admin and UltraStoreAdmin keep their own until their
  phases. The account, its roles and its second factor are the same in all of them, and
  the Django site asks for the second factor too.
- **How a question came decides what may be done to an account** (§7.4), and the
  server holds to it, whatever a request says. A link that proves an address is good
  for one day.
- **The 72 hours count from the second operator's confirmation.** The person sees it on
  every page where they are still signed in, and by mail. When somebody asks again
  within a day of *That was not me*, every administrator is warned.
- **The refund limit holds for the order**, not for one refund: what was given back
  before counts. Above it, whoever asked does not decide, and of an order they paid
  for themselves *support* gives back nothing alone.
- **A lost second factor is asked for where the person wrote.** A conversation the
  team began is not enough until they answer in it. Changing the second factor within
  the 72 hours ends it as well.
- **The storage pages in the browser follow the application's rule**: an exact
  address and a reason; the list of everybody is for admins and auditors.
- **A solved question opens again for 30 days**; a later one is new and names the old.
  Two years after it was solved, or after the last word in it, its words, files and
  address are removed, and a row for the figures stays (L1, as proposed).
- **Downloads by the day are those of the store's pages.** The UltraStore application
  fetches the packages of free apps past the portal, so they are missing; §8.2 needs the
  web server's log for them.

- **The standard replies, the product list and the numbers** are three pages of their
  own in UltraAdminSupport, under *The feedback service*, open to the roles that answer
  conversations. Merging and forwarding stay with the feedback; a question of somebody
  who needs help is not merged and not forwarded.

**Still to be seen:** how many questions come, and whether 50 euros, 72 hours and 30
days are right. The refund limit, the days to set the second factor up and how long a
question is kept are settings; the 72 hours and the 30 days stand in the code.

---

## 15. Phase 2 as built

- **The portal describes the pages, the application draws them.** What a publisher's
  page holds and what may be done there stands once, in the portal (`desk/`), beside the
  rules it follows. A page more there needs no new application. Its words come as names
  the application has in its languages.
- **The browser's pages stay.** Both call the same functions, so nothing can be decided
  by one of them that the other would refuse. In the browser alone remain who is an
  operator, the news, the cloud storage's offers and the figures.
- **A checked person's name, papers and notes are opened one by one**, each opening in
  the audit log, and they are not on the pages before. The letter with the code is
  printed from the window and never written to the disk.
- **Money moves in one place only**: an affiliate's payout through Skrill, and it asks
  for the second factor again. Every other payout is made at the bank and marked as paid.
- **A mail allows nothing on an account**, as §7.3 says, and a forged one cannot get into
  somebody else's conversation: an answer is found by the mail it answers *and* the
  sender's address.
- **Nothing is answered by itself**, no receipt either: it would go to whatever address
  somebody wrote into a mail. Whether a notice to dsa@ or abuse@ has to get one at once
  (Article 16 of the Digital Services Act) is a question for the lawyer, with L3.
- **What looks automatic stays unread in the mailbox**: absence notes, what the mail
  server calls spam, and in support@ newsletters. In the other mailboxes a notice may
  well come from a system, so there it is taken.
- **Nothing is deleted in a mailbox.** How long mails stay there is set where it lives,
  and has to fit the two years of L1.

**Still to be seen:** whether five minutes, five conversations a day from one address
and 500 mails a day from one mailbox are right; the last two stand in the code.
