# UltraCloud Admin

## Overview

UltraCloud Admin is where the ULTRA OS team sees **what ULTRA OS Cloud earns
and what it costs**. ULTRA OS keeps the files of its users in its own bucket
at a storage hoster and sells the storage in packages, so there are two sides
to it: what the accounts pay, and what the hoster and the payment provider
take. The dashboard puts both beside each other, for now and for any range of
days. It is also where the team keeps **the plans**: what people can buy, for
how much, and from which day to which. It ships as `Apps/UltraCloudAdmin`, a window built from UltraCanvas
elements, on `UltraCloudAdminCore` (`CloudAdminClient`, `CloudAdminSettings`
in `Apps/UltraCloudAdmin/core/CloudAdminClient.h`). It is an internal tool of
the team's and never in a public package.

- Version: its own, from the first line of
  [`Docs/UltraCloudAdmin/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Cloud storage*, *The amounts* and *What it earns and costs*), the calls under
  `/v1/storage/admin/`. The portal does the sums, the window shows them.
  `--service URL` or `ULTRACLOUD_ADMIN_URL` names another portal; the default
  is `https://store.ultraos.eu`.
- Files: `settings.json` in the application's data folder (`UltraCloudAdmin`
  under the platform's application data root), written for the user alone: the
  portal's address, the session, the email last signed in with.
- The key to the bucket is not in this application and never comes to it: the
  portal alone has it.

## Signing in

With an **operator's account at the UltraStore portal** - the account made an
operator there with a role (the portal's README, *The operator's staff*), the
same one UltraFeedback Admin and ULTRA OS News Admin sign in with. The window
sends the email and the password, and the code of the authenticator app when
the account has two-factor sign-in, to the portal
(`POST /v1/operators/signin`) and keeps the session it gets. The session lasts
some hours; when it is over, the window asks for the sign-in again. *Sign out*
ends it at the portal too.

Every role reads the dashboard, the plans and the prices. Only an
**administrator** changes a plan or a price (the portal's permission
`money.manage`); for the others the buttons that change something are not
there.

*Help with signing in*, at the foot of the sign-in window, opens this section
in the web browser.

**Becoming an operator.** Once per person, at the portal:

1. The person registers an ordinary account at `https://store.ultraos.eu`
   and confirms its email address.
2. An operator who is a superuser opens the portal's admin site
   (`/admin/`, *Users*, the account, *Permissions*), ticks *Operator* and
   chooses the role - **admin** to change plans and prices, any other to read. The
   very first operator is made on the server with `ultrastore-portal
   createsuperuser`.
3. The person should turn on two-factor sign-in (`/account/two-factor/`, any
   authenticator app such as UltraAuthenticator); the window then asks for its
   six digits, or one of the recovery codes, in *Code*.

**When the sign-in is refused:**

| The window says | Because |
|---|---|
| the email or the password is wrong | they are - or the address is not confirmed yet, or the account is closed |
| the account is not an operator's | *Operator* is not ticked on it in `/admin/` |
| the account has two-factor sign-in | *Code* was empty or the code wrong: enter the authenticator's current six digits |
| too many tries | ten failed tries in a quarter of an hour: wait a little |
| the service cannot be reached | *Store* names the wrong address, or the machine is offline |

A script can skip the window: `ULTRACLOUD_ADMIN_TOKEN` gives an operator's
session (the `token` of `POST /v1/operators/signin`) to use.

## The dashboard

### Now

What there is at this moment, whatever range is chosen below:

| Tile | Says |
|---|---|
| **Storage used** | how much the bucket holds, and how much was sold to the accounts that pay |
| **Accounts with files** | accounts that keep something, and how many files |
| **Paying accounts** | subscriptions that run, and how many of them end because they were cancelled |
| **Monthly income** | what the running subscriptions bring in a month without VAT; one paid by the year counts a twelfth |
| **Monthly storage cost** | what the hoster takes in a month if the bucket stays as full as it is now |

A line under the tiles counts the accounts that are nearly full, over their
limit or stopped. *Accounts in the browser* opens the portal's page where each
account's limit is set.

### A range of days

**Today**, **7 days**, **30 days**, **This month**, **Last month**, **This
year** and **Last year** choose a range; **From** and **to** take any other
days. Days are those of UTC, as at the portal. Every number of the range is
held against the range before: this month against the same days of the month
before, any other days against as many days before them.

| Tile | Says |
|---|---|
| **Income without VAT** | what was paid, less what was paid back, less the VAT |
| **Storage hosters** | what the hosters take for these days |
| **Payment provider** | what the payment provider keeps of the payments |
| **What is left** | the income without VAT, less the two before |
| **New paying accounts** | accounts whose first subscription began |

Under them: the income with the VAT, the VAT in it, the number of payments,
what was paid back, and the accounts that stopped paying.

Three charts show the course of the range - income and costs, storage used,
paying accounts - by the day up to 45 days, by the week up to 200 days, by
the month beyond.

### Costs by storage hoster

A row for each hoster that kept files or cost something in the range: what it
cost in all, for the storage, the requests, the traffic and as a fixed fee,
and then what that was for - what it held on average, the requests that write
and read, what was fetched. With more than one hoster the last row adds them
up.

**These costs are an estimate, not the bill.** They are reckoned from what the
bucket held on every day, the requests the portal counted and the hoster's
prices of that day. The hoster rounds in its own way, and requests the portal
does not see - a link opened many times, somebody working at the hoster's own
console - are not in it.

### Plans, on the dashboard

What there is now of each plan, the free storage included: its size, its
accounts, what they keep, what they bring in a month, what their storage costs
and what is left. The storage's cost is taken here without what the hoster
gives free every month. A plan counts as it was bought: after a new name or
size there are two rows, one for those who have the old one. *Open the plans*
leads to the page where they are kept.

### What the window says when it does not know

- *How much is stored is known from … on*: the portal writes down once a day
  what the bucket holds. For the days before the first record there is no
  storage cost.
- A hoster **without a price** costs nothing in the sums, and the window says
  so.
- The payment provider's share is **not entered**: *What is left* is then too
  high by it.

## Plans

What people can buy at the store, `/storage/` there: a row for each plan with
its size, its prices, its days, where it stands today and how many
subscriptions run on it.

| Status | |
|---|---|
| **On sale** | people see it and can buy it |
| **Planned** | its first day is still to come |
| **Ended** | its last day has passed |
| **Switched off** | *Offer this plan* is not ticked |
| **Not shown** | it is on sale, but everybody has as much storage without paying |

**New plan...** makes one; **Change...**, or a double-click, opens the one that
is selected with everything of it:

| Field | |
|---|---|
| **Name** | such as *Basic*; without one the size stands for it |
| **Size, GB** | all the storage of the account, the free storage included; 1024 GB are 1 TB |
| **Price per month**, **Price per year** | VAT included; an empty one means it is not sold that way, and a plan needs one of the two |
| **First day**, **Last day** | from when and until when somebody can buy it, both days included and in UTC; empty: at once, and without an end. *Clear* in the calendar empties a day |
| **Offer this plan** | without the tick nobody can buy it, whatever its days |

**Every change is for new buyers.** Whoever has a plan keeps its size, its name
and its price until they cancel it, also after its last day. There is no way
to raise the price of a subscription that runs.

**A new price from a day on.** On one day a size is on sale once, so the store
always knows which plan of 100 GB it sells today:

1. Select the plan, **Change...**, and set **Last day** to the day before, for
   example 31 January.
2. Select it again and press **Copy...**: the copy begins on 1 February by
   itself. Type the new price and save it.

The copy is *Planned* until its day and takes over then without anybody doing
anything. To change a price at once, change it in the plan itself.

**Delete...** is for a plan nobody has bought. One that was bought is part of
the books: give it a last day, or do not offer it any more.

**For everybody** holds what is not a plan: the free storage, the currency of
all plans, and the largest file ChatCube sends through the storage of somebody
with a plan and without one. These count at once, for the accounts there are,
too: less free storage puts everyone over the limit who keeps more than that
without paying. Nothing of theirs is deleted, but new files are refused.

## Hosters and prices

A hoster is a place where the files of ULTRA OS Cloud are, or were, stored.
The portal knows by the address of its bucket which one is used now, and adds
a hoster it does not know by itself, without a price. **Add a hoster...** is
for one that costs something and keeps no file of the cloud's, such as a
backup.

**A price begins on a day** and holds until the next one begins. So a change
of the hoster's prices is a new price with its first day, and the costs of the
days before stay as they were. **New price...** starts from the numbers of the
latest one.

| Field | |
|---|---|
| **Valid from** | the first day of the price |
| **Currency**, **Exchange rate** | the currency the hoster bills in, and how much of it one euro is; 1 for the euro itself |
| **One GB is** | 1,000,000,000 bytes, or 1,073,741,824 where the hoster counts so |
| **Storage, per GB and month** | the price, and the **GB free every month** |
| **Per million writes**, **per million reads** | requests; at Cloudflare *Class A* and *Class B*; each with what is free every month |
| **Traffic, per GB fetched** | 0 at Cloudflare R2; with what is free every month |
| **Fixed amount per month** | a base fee |

Numbers can be typed the way the language writes them: `0,0185` or `0.0185`.

Cloudflare R2's Standard storage is there from the start: 0.015 USD a gigabyte
a month, 0.0185 USD from 1 January 2027, 4.50 USD a million writes, 0.36 USD a
million reads, nothing for traffic, 10 GB, a million writes and ten million
reads free. **The exchange rate is one to look after**: the one it comes with
is of the day the portal's version was made.

**Payment provider**: the percentage and the fixed amount it keeps of every
payment. It keeps them of a payment that is paid back, too.

Every change is written to the portal's audit log under the operator's name.

## The command line

| | |
|---|---|
| `UltraCloudAdmin` | the window |
| `--service URL` | the portal, in place of the one in the settings |
| `--version`, `--help` | |
