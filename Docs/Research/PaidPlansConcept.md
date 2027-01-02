# Paid plans for the ULTRA OS services (Concept)

**Date:** 2026-12-24, brought up to date 2027-01-02
**Status:** Concept, built in part. **There:** the cloud storage with its
plans and its drive, ChatCube's files up to 2 GB through it, and the store's
plans for every other product (`/plans/`, `/operator/plans/`), of which none
is on sale. **Not there:** the AI gateway, meetings, organisations, and the
applications showing a plan. Of the nine decisions in §11 four are made and
five are open, each with a recommendation.
**Scope:** what ULTRA OS charges for, how the plans are cut, what a person
sees, and in which order it is built. Three products to start with: cloud
storage (UltraFiler), ChatCube with cloud and with meetings, and cloud AI
(UltraAI).
**For the implementation:** [`Docs/UltraAccount/PaidPlans.md`](../UltraAccount/PaidPlans.md)
is the guide the code is written from - the data, the calls, and what each
application has to do. This document says *what and why*, that one *how*.

What is said about this repository was checked against the tree on the first
of these dates, and what changed since on the second. What is said about other companies' prices and about the law comes
from the sources in §12; what could not be read at its source is marked
**[to check]**. §9 is a list for a lawyer and a tax adviser, not advice.

---

## 1. The concept in short

**Everything that runs on the person's own computer stays free and needs no
account. We charge for what runs on our servers and costs us money every
month. Whoever buys a plan does so with an UltraAccount, and every
application on the machine then has it.**

| Decision | Reason |
|---|---|
| **A paid plan needs an UltraAccount; nothing else does** | The plan has to belong to somebody, so that it works on the next computer too. ChatCube, UltraFiler and local AI go on working without one. |
| **Three products, not one plan per application** | Cloud storage, cloud AI and ChatCube Enterprise are the three things with a running cost. UltraMail or UltraOffice have none of their own: they *use* the storage or the AI a person already pays for. |
| **ChatCube's paid account is the UltraCloud storage plan** | A second "ChatCube Plus" would sell the same storage twice. Whoever has a paid storage plan gets ChatCube's cloud with it, by itself; whoever starts in ChatCube is sold that same plan there. |
| **ChatCube Enterprise is per seat, for an organisation, and adds meetings** | A meeting needs a media server, and a company needs one invoice, an administrator and people who come and go. |
| **The host pays, guests join free** | It is what lets a meeting be sent to a customer. Guests need no plan and no UltraAccount. |
| **UltraAI Cloud is a monthly allowance, never "unlimited"** | Every request costs us money at the model's host. An allowance is the only form that cannot lose money on a heavy user. |
| **Local AI stays the default** | A plan adds a choice per service; it never moves a request to the cloud that nobody chose to send there. That is UltraAI's rule today (`UltraAIRouting.h`) and stays. |
| **Applications ask for abilities, never for plan names** | "May this person hold meetings?", not "is this an Enterprise customer?". Prices, sizes and bundles can then change on the server without a new release of any application. |
| **The server enforces, the application only shows** | An application can be changed by whoever runs it. The storage refuses the file over the limit, the AI gateway counts, the relay opens the meeting. |
| **When a plan ends, nothing is locked in** | Files can be read and taken out, chats stay on the computer, local AI goes on. |

## 2. What exists, and what is missing

More of this is built than one would expect. The store portal can sell:

| Part | Where | State |
|---|---|---|
| The account every service signs in with | `Server/UltraStorePortal`, *One sign-in for every service* | built |
| One sign-in for all applications on a machine | `UltraAccountCore` (`Apps/UltraAccount/core`) | built |
| Orders, Stripe, renewals, refunds, VAT, invoices | the portal's `billing/` | built; **never run against Stripe itself** (its own README, *Payment providers*) |
| Cloud storage plans: sizes, prices, buying, the limit per account | the portal's `storage/`, `GET /v1/storage`, UltraCloud Admin | built; the files lie in the project's own bucket at Cloudflare R2, and the limit is held |
| The drive *ULTRA OS Cloud* | `UltraCloud`'s provider `ultraos` | built |
| ChatCube's files up to 2 GB through the sender's storage | ChatCube Direct, the portal's `storage/sharing.py` | built |
| Plans of every other product: what each allows, prices, buying, renewing, ending | the portal's `plans/`, `GET /v1/plans` | built 2027-01-02; **no plan made, none on sale** |
| Drives, uploads, share links, "how full is it" | `UltraCloud/`, UltraFiler | built, for Nextcloud, Dropbox, OneDrive, Google Drive, FTP and others |
| "The cloud storage is full" | `ResultCode::StorageFull`, UltraFiler 1.107.56 | built |
| ChatCube's own chats, groups, 1:1 calls | `Server/ChatCubeRelay`, ChatCube Direct | built, free |
| Cloud AI with the person's *own* key at a provider | UltraAI's `anthropic`, `openai`, ... adapters | built |

**Missing:**

1. **The way from a plan to the service behind it**: an application and our
   servers asking what an account may do. The portal sells and keeps it; only
   the storage and the relay's SMS go by it.
2. **The AI gateway** - the server that takes a customer's request, checks
   the plan, counts, and passes it on.
3. **Meetings** - group calls do not exist in ChatCube. They need a media
   server and are the largest single piece of work here.
4. **Organisations** - a customer with several people, one invoice, a VAT id.
5. **Every application's side**: showing the plan, offering it, using it.

## 3. What is paid and what is free

**The test for a new idea: does it cost us money each month for as long as
the person uses it?** If yes, it belongs in a plan. If no, it is free - or it
is a program sold once through UltraStore, which can do that already.

| Free, without an account | Free, with an UltraAccount | Paid |
|---|---|---|
| All desktop applications | A small amount of storage (5 GB is the portal's starting value) | More storage |
| ChatCube: chats, groups, 1:1 voice and video calls, files up to 64 MiB | The account itself, recovery keys, purchases | ChatCube's cloud: large files, one upload for a whole group |
| Local AI: every model the computer can run | | UltraAI Cloud |
| Cloud AI with one's own key | | ChatCube Enterprise: meetings, seats, administration |
| Drives at Dropbox, OneDrive, Google, Nextcloud, FTP | | |

Three promises go with it. They cost nothing and are what a customer of
Google or Microsoft does not get:

- **What is free today stays free.** No ability an application has now moves
  behind a plan.
- **Another service is never made worse.** UltraFiler goes on treating a
  Dropbox drive as well as ours.
- **No advertising for plans.** An offer appears where a person reaches for
  the thing that needs it, and in the settings. Not at the start, not as a
  notification, not twice.

## 4. The plans

### 4.1 UltraCloud Storage

Space for files, for one person. **One amount, used by every application.**

| | Free | Paid |
|---|---|---|
| Space | 5 GB | six sizes from 20 GB to 10 TB (§5) |
| In UltraFiler | a drive named *ULTRA OS Cloud*; to come: there as soon as one is signed in | the same, larger |
| Share links, with password and end date | yes | yes |
| In UltraMail, UltraSnip | attach or share by link | the same |
| **In ChatCube** | not by itself; the drive can be used by hand | **used automatically** (§4.2) |

- A plan is the *whole* amount, not an addition: the portal's rule, kept.
- **Files in the drive are encrypted on the way and on the server's disks,
  but whoever runs the server could read them.** That is so with every
  storage of this kind, and the product page says it. What ChatCube puts
  there is encrypted before it leaves the computer, and we cannot read it.

### 4.2 ChatCube

Three steps on one ladder:

| | ChatCube | ChatCube with UltraCloud | ChatCube Enterprise |
|---|---|---|---|
| Who | everybody | a person with a paid storage plan | an organisation, per seat |
| Account | a ChatCube ID only | ChatCube ID and UltraAccount | the same, in an organisation |
| Chats, groups, 1:1 calls | yes | yes | yes |
| Largest file | 64 MiB | 2 GB | 2 GB |
| A file to a group of 50 | sent 50 times | uploaded once | uploaded once |
| A file to somebody who is offline | through the relay, up to 64 MiB | through UltraCloud | through UltraCloud |
| Storage | none | the plan's | 100 GB a seat |
| **Meetings** | join as a guest | join as a guest | **hold them**: up to 100 people, screen sharing |
| Administration | | | seats, invitations, one invoice |

**"Automatic" means:** the person buys the plan, ChatCube notices, connects
the storage without asking for a server or a password, says so once, and
from then on puts files there by itself. One switch turns it off. The person
who *receives* a file needs no plan, no account and no newer habit: it is a
file in the chat as before.

ChatCube's identity is not touched. A ChatCube ID stays a key made on the
computer; the account is linked to it for the plan alone, and the relay does
not learn whose account it is.

### 4.3 UltraAI Cloud

For whoever has a computer too weak for good local models, or wants a better
one than it can run.

| | Local AI | Own key | UltraAI Cloud | UltraAI Cloud Pro |
|---|---|---|---|---|
| Where it runs | this computer | the provider's | through our gateway | the same |
| Costs | nothing | the provider's bill | a fixed price a month | a fixed price a month |
| Set-up | a download | an account elsewhere, a key | none | none |
| Allowance | the computer's | the provider's | normal use: chat, translation, transcription, reading text in pictures | about 2.5 times as much, and the large models |

- **After buying, UltraAI asks once which services should use the cloud**
  (chat, translation, speech to text, ...), and it can be changed service by
  service. Files and texts leave the computer then, so it is a question and
  not a default.
- **The person sees a bar in percent and the day it starts again.** Not
  tokens, not credits.
- **When it is used up**, the application says so and offers what there is:
  go on with the local model, wait, or a larger plan. No surprise bill, ever.
- **Not in the first version:** pictures, video and music. One video can
  cost as much as a month of chat.
- **Every application that uses UltraAI has it**, without a line of its own:
  UltraClipboard's *Extract text* today, others as they come.

### 4.4 The other applications

| Application | Plan of its own? | What a plan does for it |
|---|---|---|
| UltraMail | no | large attachments go as an UltraCloud link by itself |
| UltraOffice, Texter, UltraPaint, ArtCreator | no | open and save on the UltraCloud drive |
| UltraSnip | no | *Share* gives a link at once |
| UltraClipboard | no | text from pictures and recordings with UltraAI Cloud |
| UltraAlbum | later | backup of the phone's photos: the strongest reason there is to buy storage |
| UltraPassword, UltraAuthenticator, UltraToDo | no | their data is tiny: syncing it can be free for every account |
| UltraPress | later, its own product | hosting a website costs us money each month and is worth a plan |
| UltraFIBU | to be decided on its own | a business program; a licence through UltraStore fits better than a plan here |
| UltraClaude | no | runs on the person's own Claude subscription, which is not ours to sell |

## 5. Prices

**Starting values.** They follow what people know from others (§12) and
include VAT, except for the organisation's.

**The storage is decided otherwise since** (2026-12-29): Mini 20 GB for 0.99,
Basic 100 GB for 2.49, Plus 500 GB for 9.99, Premium 1 TB for 19.99, Business
2 TB for 35.99 and Business Pro 10 TB for 179.99, all by the month. They are in
the portal; the three storage rows below are this concept's first proposal and
kept for the reckoning under them, which was made for a storage at 6.49 to 8.70
per TB. What it earns at the real prices is on UltraCloud Admin's dashboard.
AI and Enterprise are as they were proposed.

| Plan | A month | A year |
|---|---|---|
| UltraCloud 100 GB | 1.99 | 19.99 |
| UltraCloud 500 GB | 3.99 | 39.99 |
| UltraCloud 1 TB | 6.99 | 69.99 |
| UltraAI Cloud | 9.99 | at first by the month only |
| UltraAI Cloud Pro | 19.99 | at first by the month only |
| ChatCube Enterprise, per seat, **without VAT** | 7.90 | 79.00 |

For comparison: Google One is reported at 1.99 for 100 GB and 9.99 for 2 TB,
iCloud+ at 2.99 for 200 GB; ChatGPT Go at about 8, Mistral's Le Chat Pro at
14.99, ChatGPT Plus at about 23; Zoom Pro at 15.99 per licence.

**What is left of a price.** Reckoned with 19 % VAT, Stripe's 1.5 % + 0.25
for a European card and 0.7 % for the subscription, and storage bought at
6.49 to 8.70 per TB and month:

| Plan | Paid | After VAT and fees, per month | Storage if completely full | Loses money above |
|---|---|---|---|---|
| 100 GB, monthly | 1.99 | 1.38 | 0.65 - 0.87 | never |
| 100 GB, yearly | 19.99 | 1.34 | 0.65 - 0.87 | never |
| 500 GB, monthly | 3.99 | 3.02 | 3.25 - 4.35 | 69 - 93 % full |
| 1 TB, monthly | 6.99 | 5.47 | 6.49 - 8.70 | 63 - 84 % full |
| 2 TB at Google's 9.99 | 9.99 | 7.93 | 12.98 - 17.40 | 46 - 61 % full |

Four things follow:

1. **The yearly 100 GB plan earns as much per month as the monthly one**,
   although it is 16 % cheaper: twelve small payments cost 3.5 in fees, one
   costs 0.7. Small plans should be offered by the year first.
2. **No 2 TB plan at Google's price.** At 9.99 it loses money on whoever uses
   half of it. (Ours is 35.99.)
3. **An AI plan of 9.99 leaves 7.93.** An allowance that costs us **4.50** at
   the model's host leaves 3.43 for the gateway, support and profit; Pro
   leaves 16.11, with an allowance of 11. The allowance is the number to
   turn when a host changes its prices - which is why AI is not sold by the
   year at first.
4. **A free account costs up to 4 cents a month** if its 5 GB are full, and
   nothing if they were never used. In a bucket there is nothing
   to make ready beforehand, so an unused one really costs nothing.

A meeting is cheap to carry and expensive to build: ten people for an hour
move about 11 GB, one or two cents of traffic at a European host. The seat
pays for the work, not for the bandwidth.

## 6. A plan's life, as a person sees it

1. **The reason.** The person sends a 300 MB video in ChatCube, or a drive
   is full, or a model is too large for the computer. The application says
   what does not go and what would make it go: one dialog, the same in every
   application, with the plans, their prices, and *Not now*.
2. **The account.** Whoever has none creates one: *Sign in* and *Create an
   account* open the browser, as today.
3. **Paying** is in the browser too, on the store's page and then Stripe's.
   No application ever sees a card.
4. **It works.** The application was waiting and notices within seconds. The
   person does not restart, enter a code, or sign in again.
5. **It renews** until it is cancelled - in UltraAccount or on the web, in
   two clicks, without a reason and without a form.

| State | What the person has | What the applications say |
|---|---|---|
| Active | everything | nothing |
| Payment failed | everything, for 7 more days | one line: *The payment did not go through* and a link |
| Cancelled | everything until the paid day | in the settings: *Ends on 24 January* |
| Ended | what is free | once: *The plan has ended*, and what that means here |
| Refunded, or charged back | what is free, at once | the same |

**What happens to what is there when a plan ends:**

| | |
|---|---|
| Files over the free amount | stay; they can be read, downloaded and deleted, and nothing new is accepted. **After 90 days, with three mails before it, what is over the amount is deleted** - or else one month of 1 TB would buy storage for life (§11, 5) |
| Files sent in ChatCube | open for as long as they are stored; what was received is on the receiver's computer |
| AI | goes back to local models. No conversation is lost: they are on the computer |
| Meetings | a running one is not cut off; no new ones |
| An employee who leaves | the seat is free for somebody else; their ChatCube ID and chats are their own and stay |

## 7. Organisations

ChatCube Enterprise is the first product bought by a company, so it brings
the customer of that kind:

- An **organisation** has a name, an address, a country and a VAT id, an
  owner, administrators, and **seats**. It is made on the web when the first
  seats are bought. One seat is enough: a freelancer is an organisation too.
- **An administrator invites by e-mail.** Whoever accepts with their
  UltraAccount has the seat. The company pays for the seat; the account
  belongs to the person.
- **The organisation sees who has a seat and nothing else** - not the chats,
  which are encrypted, and not who met whom.
- **One invoice**, without VAT for a company in another EU country (reverse
  charge) - which the portal cannot do yet.
- **Seats are added in the middle of a period** and paid for the rest of it.
  Today every change is a new subscription "paid from today" with nothing
  given back: fine for 1.99, not for ten seats bought by the year.

Later, when companies ask for it: a relay on the company's own server,
sign-in through the company's directory, longer meetings, recordings.

## 8. How it is built, on one page

```
        UltraAccount  ─────  the store portal  ─────  Stripe
             │                  sells the plans; knows what each
             │                  account may do: its ENTITLEMENTS
             │                        │
   every application                  │ sets the limit          a signed ticket,
   asks once: what                    │ when a plan changes     good for an hour
   may this person do?                ▼                                 │
                            ┌─────────────────┬─────────────────┬───────┴─────────┐
                            │ UltraCloud      │ UltraAI gateway │ ChatCube relay  │
                            │ storage         │ counts, passes  │ and media       │
                            │ refuses the     │ on, refuses     │ server: opens   │
                            │ file over it    │ when used up    │ meetings        │
                            └─────────────────┴─────────────────┴─────────────────┘
```

- **An entitlement** is a name and a value: `storage.bytes = 1 TB`,
  `chatcube.meetings = true`, `ai.allowance = 4500`. A plan is a list of
  them, set by the operator on a web page. An application asks for a name;
  which plan it came from it need not know.
- **A new plan is data, not code**: a row on the operator's page. (Only a
  bundle of two products needs some: a plan is of one product today.)
- **A ticket** is how one of our servers learns what a person may do without
  being handed their account. It names the service it is for and no other,
  and says nothing about who the person is.

Everything beyond this page is in the
[implementation guide](../UltraAccount/PaidPlans.md).

## 9. For the lawyer and the tax adviser

The seller is ULTRA OS Development GmbH, so German consumer law applies to
these plans from the first one. What touches the software:

1. **A yearly plan may not simply renew for another year.** For consumers, a
   contract that renews by itself may do so only for an indefinite time and
   must then be ending within a month (§ 309 no. 9 BGB, since March 2022).
   The portal charges a second whole year today. Whether the rule covers
   cloud storage is **[to check]**; the safe form is easy: from the second
   year on, cancelling gives back the months not used. *It has to be built
   before a yearly plan is sold.*
2. **Two buttons on the web, both usable without signing in:** *cancel the
   contract* (§ 312k BGB) and, since 19 June 2026, *withdraw from the
   contract* (§ 356a BGB) for the first 14 days. The portal has the first
   behind a sign-in or an order's secret link, and not the second.
3. **What a person owes who withdraws** after using the service for ten days.
4. **Changing a price** for running subscriptions. The portal never does: a
   running plan keeps its price. For AI that may not hold for years.
5. **Apple and Google.** On an iPhone, an application may give access to
   cloud storage or calls bought elsewhere without Apple's in-app purchase
   *only if it has no purchase and no call to purchase in it* (App Review
   Guidelines 3.1.3(f); 3.1.3(c) for what is sold to organisations). So
   ChatCube for iOS **shows a plan and never offers one**. AI is not on
   Apple's list and is **[to check]**; so are Google's rules.
6. **The EU Data Act** (since September 2025): a customer of a cloud service
   may leave with at most two months' notice and take their data along, and
   from 12 January 2027 leaving may cost nothing. Whether it covers these
   plans is **[to check]**; monthly plans and a drive one can copy from meet
   it as they are, a year of Enterprise seats may not.
7. **Business customers**: VAT id, reverse charge, a data processing
   agreement.
8. **Privacy**: a declaration for each service (`Docs/Legal/Privacy/`) -
   storage, gateway, meetings - naming the host. For AI: where the models
   run, that nothing is kept and nothing trains a model, and an agreement
   with their host that says the same.
9. **The model hosts' terms** must allow their service to be sold on inside
   ours.

## 10. In which order

Of these, phase 1 has its first part (the portal's plans), and phases 2 and 3
are there but for what the guide's §8 and §9 name as left. Phase 4 is next.

| Phase | What | Done when |
|---|---|---|
| **0. Ready to sell** | the decisions of §11; the run in Stripe's test mode (already first on the portal's own list); the two buttons and the yearly refund (§9) | one test purchase, renewal, refund and cancellation went through |
| **1. The foundation** | plans and entitlements in the portal; tickets; `UltraAccountCore` reads them; the one dialog every application shows; plans in the UltraAccount window | an operator makes a plan, a test account buys it, an application sees it within seconds and loses it when it ends |
| **2. UltraCloud Storage** | the storage service; its limit set by the portal; the drive in UltraFiler | a stranger buys 100 GB and copies a folder into it without typing a server name; the file over the limit is refused by the server |
| **3. ChatCube with cloud** | files through UltraCloud, encrypted; automatic | a 1 GB video reaches a group of ten, one of them offline and one without an account, uploaded once |
| **4. UltraAI Cloud** | the gateway; the provider; the choice per service, for every application | a computer without a model translates a page in the cloud; at 100 % it stops and offers the local model |
| **5. ChatCube Enterprise** | organisations, seats, VAT ids; the media server; meetings | a company of five buys seats, invites, and meets with two guests |

**Why this order.** Phase 1 is needed by all of them. Storage comes first
because its shop is already built and ChatCube's cloud rests on it. AI needs
only phase 1 and can go before 2 or 3, or beside them. Enterprise is last: it
is the most work, needs the most law, and a meeting has to be good on its
first day.

## 11. What has to be decided

**Decided**: numbers 1 to 4; the first on 2026-12-24 in answer to this
document, the others as the storage was built. Numbers 5 to 9 are open.

| # | Question | Recommendation |
|---|---|---|
| 1 | Is ChatCube's paid account the UltraCloud plan, or a plan of its own? | **Decided: the UltraCloud plan** (§4.2). There is no "ChatCube Plus". Splitting them later is a row on the operator's page; merging two sold plans later is not. |
| 2 | The sizes and prices of §5? | **Decided for the storage** (2026-12-29): the six offers named there. AI's and Enterprise's are open; as starting values, those of §5. |
| 3 | Does the free account keep 5 GB? | **Decided: yes**; the operator's to change. |
| 4 | Who keeps the files? | **Decided: the portal, in a bucket of the project at Cloudflare R2**, which can be held in the European Union. This document had recommended a Nextcloud. |
| 5 | What becomes of files over the limit when a plan has ended? | **Deleted after 90 days, with three mails before it.** The portal says "nothing is deleted", and that is so today; it is right for the first weeks and too expensive for ever. |
| 6 | Whose models does UltraAI Cloud use? | **Rented by the request from hosts with servers in the EU**, no graphics cards of our own until there are customers: no fixed cost while nobody has bought. |
| 7 | Which media server for the meetings? | **LiveKit** on our own servers, after a two-week trial. It replaces the earlier note in `Docs/ChatCube/HANDOFF_UltraIM_ChatCube.md`, which named mediasoup: mediasoup is a library to build a server from; LiveKit is the server, free to run (Apache 2.0), with end-to-end encryption, a C++ client, and a browser client for guests. The trial has to show that its C++ client fits beside UltraRTC. |
| 8 | Who may hold a meeting? | **Seats of an Enterprise plan; everybody may join.** |
| 9 | Does an affiliate earn on plans? | **Not at first**, as with storage today. Built so. |

## 12. Sources, and what was not verified

**This repository:** `Server/UltraStorePortal/README.md` (*Buying*, *Cloud
storage*, *One sign-in for every service*, *What comes next*) and its
`storage/`, `billing/`, `identity/`; `Docs/UltraAccount/README.md`;
`Docs/Modules/UltraCloud/README.md`; `Server/ChatCubeRelay/README.md`;
`Docs/Modules/UltraIM/README.md` (*Provider: ChatCube Direct*);
`Docs/Modules/UltraAI/Adapters.md`; `UltraAI/include/UltraAIRouting.h`.

**Prices** are from secondary sources, found 2026-12-24, and are to be
checked at each provider before ours are set:
[Google One and iCloud+ in Germany](https://www.spliiit.com/en/blog/google-one-vs-icloud-vs-dropbox),
[AI subscriptions](https://tech-insider.org/abonnements-chatgpt-claude-gemini-mistral-2026/),
[Zoom](https://www.giga.de/tech/zoom-abo-preise-2025-kosten-von-basic-pro-business--01J4S5C066XXX2WXBWX27174AR),
[Stripe](https://stripe.com/de-at/pricing) (the card and subscription fees
are those of other European pages of theirs),
[Hetzner object storage](https://www.hetzner.com/storage/object-storage/pricing/)
(6.49 a month with 1 TB in it; the price of a further TB is given as
[8.70](https://sliplane.io/blog/hetzner-object-storage-alternatives) and as
about 5).

**The law:** § 309 no. 9 from
[a publisher's summary](https://www.haufe.de/id/beitrag/1-gesetz-fuer-faire-verbrauchervertraege-2-stillschweigende-vertragsverlaengerung-HI14945046.html),
the withdrawal button from the
[chamber of commerce](https://www.ihk.de/osnabrueck/recht-und-fair-play/recht/internetrecht/widerrufsbutton-ab-juni-2026-6975440),
the Data Act from
[a law firm](https://www.dlapiper.com/en/insights/publications/law-in-tech/2026/cloud-exit-under-the-eu-data-act).
The statutes themselves could not be opened from here. Apple's guidelines
were read in [their version of 16 October 2026](https://developer.apple.com/app-store/review/guidelines/).

**Engines:** [LiveKit](https://github.com/livekit/livekit) and its
[C++ client](https://github.com/livekit/client-sdk-cpp) from their own
READMEs; nothing was built or tried.
