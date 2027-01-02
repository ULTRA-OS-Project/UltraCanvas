# UltraAffiliates

## Overview

UltraAffiliates is the affiliate programme of the ULTRA OS store in a
window of its own: a person shares links to what the store sells and gets a
share of what is bought through them. It ships as `Apps/UltraAffiliates`,
built from UltraCanvas elements, and does what the pages under
`/affiliate/` of the store do in the browser. Either can be used, on the
same profile.

- Version: its own, from the first line of
  [`Docs/UltraAffiliates/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *Affiliates*), under `/v1/affiliates/`. The default is
  `https://store.ultraos.eu`; `--service URL` or `ULTRAAFFILIATES_SERVICE`
  names another store, `--account URL` another account service (an `http://`
  address only on `127.0.0.1` / `localhost`, for development).
- Files: none of its own but the window's look. The session is
  UltraAccount's `session.json`
  ([`Docs/UltraAccount/README.md`](../UltraAccount/README.md)); what the
  store answers is not kept.
- One window for a person: a second start brings the first one forward.

The programme has to be switched on in the store
(`ULTRASTORE_PORTAL_AFFILIATES=1`). Where it is not, the window says that
the store runs no affiliate programme at the moment.

## What is earned

| Promoted | Earned | Who pays it |
|---|---|---|
| ULTRA OS hardware | 10 % on all sales | 5 % the store out of its fee, 5 % the ULTRA OS Project |
| ULTRA OS software | 30 % on all sales | 5 % the store out of its fee, 25 % the ULTRA OS Project |
| Everything else in the store | 5 %, and what its publisher adds | the store out of its fee, and the publisher |
| Other affiliates | 10 % of what they earn, on top of it | the store |

Each share is of the price without VAT and without delivery. The numbers
are the store's settings, and the window asks for them
(`GET /v1/affiliates/programme`): the start page never promises what the
store does not pay. A rate the store does not have - it can run without
rates of its own for ULTRA OS - leaves its card out.

A commission is approved 30 days after the sale was paid. Of hardware, whoever
sells it, the 30 days count from its delivery: until the seller has marked
the parcel delivered the list of commissions says *Waiting for delivery*, then
the day it is approved. A parcel the seller never marks as sent earns no
commission.

## The start page

Whoever is not signed in sees what the programme is: *Earn with the ULTRA
OS Ecosystem*, **Join now** and **Create an account**, a card for each rate,
the way from joining to being paid in three steps, and in small print what
the shares are of and what is held back for refunds. No account is needed to
read it.

## Signing in

With the UltraAccount, in the browser: the window has no password field. The
session is the machine's, so whoever signed in in UltraAccount or in another
ULTRA OS application is signed in here, and signing in here signs in there.

The affiliate programme asks for a permission of its own (the scope
`affiliate`), which a session from before UltraAffiliates was there does not
carry. The window then asks to sign in once more; the new session is good
for every application.

## Becoming an affiliate

Signed in without a profile, the window shows the application: the name the
links carry (it stays), the mobile number, where the links will be shared,
the name and the bank account for the payouts, and who told the person about
it. What is wrong with a field stands under the field. After it is sent, the
overview says what is still missing:

- **The phone number** is proven with a code by text, sent and typed in
  here, where the store can send texts. Otherwise the store confirms the
  number when it checks the identity.
- **The identity** is checked once, by [UltraVerify](../UltraVerify/README.md)
  in a video call where the store has it - the button leads there -, and
  otherwise by a person at the store, who writes by mail how. Somebody who was
  an affiliate before the store had UltraVerify is asked to have it done by a
  day the overview names; their links count and they are paid meanwhile.

Then the profile is active and the links count.

## The pages

- **Overview** - the money of each currency (pending, held back, the
  balance, on its way, paid) and when the next part of what is held back
  comes free; the clicks, sales, new customers and earnings of the last 7,
  30, 90 or 365 days; the earnings by week and by where they came from - the
  person's links, their customers, the affiliates they brought in -; by
  campaign and by product; and every commission with its share and where it
  stands. The pointer over a row says what of it is held back until when.
- **Links** - a link to a product, to the whole store or to becoming an
  affiliate, with the name of a campaign if one is typed: *Copy* puts it on
  the clipboard. Its QR code is beside it, in one of the eight colours that
  scan, with a line of text under it, saved as SVG for print or as PNG.
- **Products** - every paid product of the store, the shops' included, with
  what a link to it earns: from the store, from the publisher, together. A
  double click, Enter or **Make a link** opens it on the page *Links*.
- **Payouts** - each payout with its state and the bank's reference; the
  chosen one with the account it went to and the commissions in it, saved as
  CSV, and its credit note in the browser, to print or keep as PDF.
- **Affiliates** - the link that brings others in, and who came through it
  with what they earned for the person.
- **Your details** - where the links are shared and where the money goes, a
  pause (while it lasts the links win nothing), and what the store put on
  the record about a block or a ban, with the person's answer to it. When
  the bank details or the Skrill address change, the store mails the person
  and makes no payout for seven days (the store's setting), so somebody else
  in the account cannot move the money unseen. The day it pays again stands
  here, on the overview and with the payouts; a payout that was due in those
  days is made up then.

## In the code

| | |
|---|---|
| `core/AffiliateClient.h` | the service: one call for each address, `Result<T>` back; money as a decimal string with its currency; building a link, its campaign and its QR code's address. No window, no thread |
| `ui/AffiliateUi.h` | how money, days, states and errors are written, and the elements the pages share: the table as wide as its page, the form that shows the service's errors at its fields |
| `ui/AffiliateWindow.h` | the window: who is signed in, which page, the calls on worker threads |
| `ui/AffiliateStart.cpp` | the start page |
| `ui/AffiliateJoin.cpp` | signing in, applying, the review, the details, the record |
| `ui/AffiliateNumbers.cpp` | the overview, the payouts, the affiliates brought in |
| `ui/AffiliateLinks.cpp` | the links and their QR codes, the products, saving a file |

The QR code is drawn by the store, which answers each link's picture beside
the link (`/r/<name>/qr.svg`, `qr.png`); the application shows and saves
what it gets. The sign-in is `UltraAccountCore`
(`Apps/UltraAccount/CMakeLists.txt`).

`Tests/UltraAffiliatesClientTests.cpp` runs the client against canned
answers, without a network; the service itself is tested in
`Server/UltraStorePortal/tests/test_affiliate_api.py`. To try the window
against a store on the same machine:

```bash
cd Server/UltraStorePortal
ULTRASTORE_PORTAL_DEBUG=1 ULTRASTORE_PORTAL_AFFILIATES=1 python manage.py runserver 8000
```

```bash
UltraAffiliates --service http://127.0.0.1:8000 --account http://127.0.0.1:8000
```

## What it does not do yet

- No notice when something is earned or paid, here or by mail: the person
  opens the window.
- No sales outside the store: a link counts only for what is bought there.
