# The UltraStore portal

One server application for the whole store, at one address:
**<https://store.ultraos.eu>**. A [Django](https://www.djangoproject.com/)
project that is, in one place, what a store like Google Play is in two:

- the **developer console** - a person signs up, applies for a publisher
  account, creates an app, fills in its store listing, uploads a release's
  packages and sends it for review;
- the **operator's pages** - the queue of publisher applications and of
  releases in review, the decision on each, the reports, suspensions, the
  editor's picks, the audit log;
- the **store's web pages** - the front page, categories and search, an
  app's page with its screenshots, what's new and its downloads;
- **buying** - an order opened by the store's client or from an app's
  page, paid at the payment provider, the licence an app checks, a
  subscription's renewals, refunds, and the short-lived link to a paid app's
  package;
- the **JSON service** a buyer's client reads - the whole signed
  `catalog.json` the native store already parses, a browsable list of apps,
  and the checkout;
- the **account** every ULTRA OS shop and service signs in with - sign-up,
  sign-in and the profile, and an **OpenID Connect provider** through which
  another service (the store itself, cloud storage, the chat, advertising,
  a merchant's own site) signs a person in without ever seeing the password
  (*One sign-in for every service*). It can have an address of its own,
  `https://account.ultraos.eu`, served by this same application;
- **advertising** (UltraAds, its first phase) - a publisher promotes an app,
  whose own card then appears marked *Sponsored* in the store's search, its
  lists and beside similar apps; paid per click from a prepaid balance,
  chosen from what is on the page and never from who is looking - and
  somebody without a shop places a direct ad, which the operator confirms
  before it runs (*Advertising*). Off until it is switched on;
- the **feedback board** (UltraFeedback) - error reports, feature wishes,
  proposals and programming inquiries about every ULTRA OS app and
  library, the public board with its votes, and the team's side of it, as
  the JSON service the UltraFeedback applications speak, under
  `/feedback/` (*Feedback*);
- the **operator's staff** - an operator is an account with a role
  (admin, reviewer, support, auditor) and a second factor, and the team's
  desktop applications sign in here (*The operator's staff*);
- **ULTRA OS News** - the project's own announcements (a release, an
  update, a security notice, an event), written by the operator's staff and
  read on the web, as an Atom feed and by the desktop's *ULTRA OS News*
  widget (*ULTRA OS News*);
- **cloud storage** - the files an account keeps online, in an object
  storage behind the portal (Cloudflare R2 first), and how much of it: a
  free amount for everybody and larger ones sold by the month or the year,
  all of them the operator's to set (*Cloud storage*);
- **UltraVerify** - who is behind a publisher: a company, a sole trader, an
  association, a school, a university or a public authority is checked by the
  operator's staff, and a public page says what was checked. It can have an
  address of its own, `https://verify.ultraos.eu` (*UltraVerify*). Off until
  it is switched on.

It has replaced the store's small services - `Server/UltraStoreAccount`
(removed from the repository 2026-12-02), `Server/UltraStoreMarket` and
`Server/UltraStorePay` (removed 2026-12-04 with the database layer they
shared, `Server/UltraStoreDb`) - and the desktop tools' side of them: the
operator's `ultrastoreop` is removed, and `ultrastoreadmin` keeps what a
store of one's own needs. 0.1.0 was the essential path - register
a publisher, publish an app, show and serve the catalog; 0.2.0 sells; 0.4.0
is the account for every service; 0.5.0 is advertising's first phase and
0.6.0 the first half of its second; 0.7.0 splits a sale between the store
and the publisher; 0.8.0 lets a person close or delete the account; 0.9.0
reckons VAT, writes invoices and makes the publishers' payouts; 0.10.0 is
the affiliate programme's first phase, 0.11.0 its second, the customer's
binding, 0.12.0 the first part of its third, the money - the holdback and
the monthly payouts - and 0.15.0 the rest of it: the self-billed credit
note with the payout, Skrill paying it, a ban settled on the record, the
merchant's report, the affiliate's numbers, a risk score, and the native
store's links; 0.16.0 is the account for the desktop - the UltraAccount
application signs in through the provider, and the recovery keys of the
applications are kept here (*Recovery keys*); 0.17.0 lets a browser be
signed in to several accounts, with a chooser between them, and lets an
application send a person to register and get them back signed in (*One
sign-in for every service*, *Which account*); 0.18.0 is the feedback
board (*Feedback*); 0.19.0 is the operator's staff - the roles, two-factor
sign-in and the sign-in of the team's applications (*The operator's
staff*); 0.20.0 publishes the pictures as WebP and AVIF at the sizes the
pages show them, with a detail view (*The pictures*); 0.21.0 is ULTRA OS
News, the posts the desktop's widget shows (*ULTRA OS News*); 0.22.0 sells
cloud storage (*Cloud storage*); 0.23.0 sells through a payment provider
that can be changed, Stripe first (*Payment providers*); 0.24.0 keeps the
files of the cloud storage, in Cloudflare R2 or any storage like it
(*Cloud storage*, *The files*); 0.25.0 lets a file of it go to somebody
without an account, for ChatCube's large files (*A file for somebody
else*); 0.26.0 takes direct ads, confirmed by the operator, and invites to
publish and to advertise on every shop's pages (*Direct ads*, *The two
invitations*); 0.27.0 lets new products and their advertisements wait for
the operator, tells the team's applications what waits (*What waits for the
operator*) and holds an advertising policy prepared; *What comes next*
names the rest.

For affiliates 0.30.0 has an application of their own, UltraAffiliates, and
pays more on the project's own software and hardware (*Affiliates*). Of goods
the days until a seller or an affiliate is paid count from the delivery, and
what was never sent is never paid out (*Buying*, *When goods are there*); the
buyer follows the parcel by mail and in the app, and its seller is told of the
sale and reminded to send it (*The shops*, *The buyer is told*, *The seller is
told*). What the store does by itself every day has its timers (*The timers*).

0.32.0 gives the operator a say over a single account's cloud storage (*One
account*), and the storage its first offers, Mini to Business Pro (*The
amounts*). It reckons what the cloud storage earns and what it costs, hoster by
hoster, over any range of days, and answers it to the team's application
UltraCloud Admin (*What it earns and costs*).

0.33.0 gives a storage offer a first and a last day, so that a new price is
ready before its day, and lets the team make, change, end and delete the
offers from UltraCloud Admin (*The amounts*).

0.35.0 is UltraVerify's first phase, the organisations (*UltraVerify*): the
three questions, the letter, the video call, the role of the verifier, the
public page and the mark, and the publishers, who have to be verified.

0.36.0 is its second phase, the people (*UltraVerify*, *People*): identity and
age by video call or picture, the telephone number, what a service is told and
by whose leave, the code somebody shows, the application, and the affiliates,
whose identity is checked there now.

0.37.0 gives the operators' work to several people with different tasks (*The
operator's staff*): an operator has one or more of nine roles, each opens only
its parts, two-factor sign-in is every operator's, and an admin invites and
changes operators on the Staff page. People ask the team for help in one
conversation, from UltraFeedback or from a page in the browser (*Feedback*,
*Help*), and the team's application
[UltraAdminSupport](../../Docs/UltraAdminSupport/README.md) helps them
(*Helping people*).

0.39.0 puts everything else the team decides into that application (*The desk*):
publishers, releases, products and apps, affiliates and ads, payouts and tax,
UltraVerify's checks, and the audit log. And support@, abuse@, dsa@, privacy@ and
security@ are read by the portal, each mail as a conversation (*Feedback*, *The
mailboxes*).

## Decisions

| Question | Decision |
|---|---|
| How many stores, how many catalogs? | **One.** One store, one public catalog, generated from what the review published. There is no private or per-publisher catalog, and a publisher holds no signing key: a publisher is an account, the operator's key signs the catalog (decided 2026-11-20). |
| Which addresses? | **Everything of the store under one root**, `https://store.ultraos.eu` (`ULTRASTORE_PORTAL_BASE_URL`): the pages, the console, the JSON service under `/v1`, the pictures, the packages. No URL the portal writes for the store names a second host (decided 2026-11-20). **The account may have a root of its own** (decided 2026-11-24): `ULTRASTORE_PORTAL_ACCOUNT_URL`, in production `https://account.ultraos.eu` - the same application answering a second host, because the account is every service's and not the store's, and because its address is written into every token for good. |
| Who signs people in for other services? | **The portal, as an OpenID Connect provider** (decided 2026-11-24): the authorization code flow with PKCE and nothing else, written on the `cryptography` package the portal already has rather than on a fourth dependency - one flow, and every refusal of it tested (*One sign-in for every service*). |
| Compatibility with the earlier services? | **None kept** - they were not in use (decided 2026-11-20). The portal names no payment, account or marketplace service in the catalog. What is kept is the **catalog's format** (`catalog.json`, schema 2, the Ed25519 signature beside it), because it is the buyer client's, not a service's: the native UltraStore reads the portal's catalog with the parser and the verifier it has. |
| Which stack? | **Django 5.2 LTS**, with its own accounts, forms, admin site and migrations, and three dependencies in all: Django, `cryptography` (the catalog's Ed25519 signature) and Pillow (checking uploaded pictures). No front-end build: server-rendered pages on **Bootstrap 5.3**, with Dropzone for the upload areas - both copied into `static/portal/vendor/` as published, nothing fetched from another host - a theme stylesheet and one script of the portal's own (*The pages*). The JSON service is plain Django views - ten read-only endpoints do not need a REST framework. |
| Which database? | **MySQL in production** (decided 2026-11-20; MySQL 8.0 is what the tests run on, MariaDB speaks the same driver), SQLite for tests and development only. PostgreSQL works as well; the tests run on all three in CI. |
| Who sells? | **The store, through a payment provider that can be changed** (decided 2026-12-23): Stripe now, Skrill Quick Checkout (Paysafe) kept beside it, each behind one interface (`billing/providers/`, *Payment providers*). The buyer pays on the provider's page, the store never sees a card, and only the provider's signed server-to-server report pays an order. The buyer client's protocol is kept like the catalog's format: `POST /v1/checkout`, the order polled with its secret, the `ULIC1` licence, the signed link (`Apps/UltraStore/core/Purchase.cpp`). |
| Where do packages live? | **Private until published.** An upload goes into the package store under its SHA-256, which no web server serves; the publish lays the packages of *published* releases out beside the catalog. A build in review is reachable by the reviewer alone. |
| What is reviewed? | **Every publisher once, every release of an app each time, a new product of the shops once** (decided 2026-12-27; a switch on the review queue turns the products' look off), **every direct ad, and a product's advertisement whenever its card changes.** A listing edit of an app or a product that is already public is live at once - see *What comes next*. |

## The addresses

| | |
|---|---|
| `/` | the store: Discover |
| `/apps/`, `/category/<id>/` | browse, search (`?q=`, `?price=free\|paid`, `?sort=`, `?genre=` among the games) |
| `/games/`, `/games/<genre>/` | the games shop: the game of the week, the genres with their counts, Editor's picks, new releases, the demos, local co-op, learning games, free to play - all games, or one genre's |
| `/apps/<app id>/` | an app's page; `.../download/<n>/` a package by the browser, `.../report/` a problem reported, `.../buy/` buying on the web |
| `/pay/<order>/` | the hand-off to the payment provider; `.../return/`, `.../cancel/` where it sends the buyer back |
| `/orders/<order>/?secret=` | a buyer's purchase: its state, the licence, the receipt, the downloads |
| `/publisher/<id>/` | a publisher's page |
| `/market/`, `/trade/`, `/video/`, `/music/`, `/books/` | the shops beside the app store (*The shops*): each one's home; `.../browse/` and `.../g/<genre>/` browse it with its filters (`?q=`, `genre=`, `price_min=`, `price_max=`, `rating=`, `kind=`, `sort=`; the marketplace also `delivery=free`, `condition=`); `.../p/<id>/` a product's page (`.../sample/` its sample, `.../play/`, `.../play/<track>/` the file or a track for a free product or its buyer); `.../s/<publisher id>/` the seller, supplier, channel, artist or publisher in that shop |
| `/basket/` | the basket; `add/`, `line/<n>/` change it; `checkout/` the address and the mail, then one payment for every seller; `done/<checkout>/?secret=` the orders after it |
| `/orders/<order>/review/`, `.../file/`, `.../file/<track>/`, `.../return/` | on a paid product's order: the review, the bought file or track, a return asked for |
| `/account/…` | sign up, the mailed confirmation link, sign in, password reset, the profile, closing or deleting the account (`leave/`) and coming back (`reactivate/`), and `choose/`, the accounts signed in on this browser - go on as one, add another, create one. With the account at its own address these are that host's root (`https://account.ultraos.eu/signin/`), and the store's `/account/…` leads there |
| `/.well-known/openid-configuration`, `/oauth/…` | the OpenID Connect provider, at the account's host (*One sign-in for every service*) |
| `/v1/me/recovery-keys`, `/v1/recovery-keys/<id>` | the account's own JSON service, at the account's host: the recovery keys the applications leave with an account (*Recovery keys*) |
| `/sso/callback` | where the account sends a person back to the store, with two hosts |
| `/promote/…`, `/console/apps/<app id>/promote/`, `/operator/promote/` | advertising: a publisher's campaigns and balance, the *Promote* page of a listing, the operator's prices and stops; `/promote/go/<token>/` a click on an advertisement, `/promote/why/<token>/` who paid for it and why it was shown (*Advertising*); `/promote/places/` the places and their prices, `/promote/advertise/` a direct ad, `/operator/promote/ads/` *Ads to confirm* (*Direct ads*) |
| `/console/…` | the developer console |
| `/account/signin/code/`, `/account/two-factor/` | the second step of a sign-in for an account with two-factor sign-in, and the page that sets it up (*The operator's staff*) |
| `/operator/…` | the operator's pages (staff only; what one may change there is the role's) |
| `/admin/` | Django's admin site: every record as it is (staff only); `/admin/login/` is the account's sign-in, and the account chooser for somebody signed in who is no operator |
| `/v1/operators/signin`, `…/signout`, `…/me`, `…/waiting` | the team's applications signing an operator in, and what waits for one (*The operator's staff*, *What waits for the operator*) |
| `/v1/…` | the JSON service (below) |
| `/feedback/v1/…`, `/feedback/healthz` | the feedback board's JSON service, for the UltraFeedback applications (*Feedback*) |
| `/news/`, `/news/<slug>/`, `/news/feed.atom`, `/news/v1/posts` | ULTRA OS News: the posts, one post, the Atom feed and the JSON service the desktop's widget reads; `/operator/news/` where the staff write them (*ULTRA OS News*) |
| `/storage/`, `/storage/<GB>/monthly/`, `.../yearly/` | cloud storage: the free amount, how much of it is used, the offers and what the account pays for; buying one. Not there until a storage is connected. `/operator/storage/` where they are set, `/operator/storage/accounts/` who keeps how much and what is decided for one account (*Cloud storage*) |
| `/verify/`, `/verify/new/`, `/verify/case/<id>/`, `/verify/manage/<id>/` | UltraVerify: what is checked and what one's own checks wait for; an application; one check; a confirmed organisation's website and the people who act for it. `/verify/o/<id>/` is an organisation's **public page**. With an address of its own these are that host's root (`https://verify.ultraos.eu/o/<id>/`), and the store's `/verify/…` leads there. `/console/verification/` says who is behind a publisher; `/operator/verify/` is the verifiers' queue (*UltraVerify*) |
| `/v1/packages/<sha256>.<format>` | the packages of published releases, served by nginx |
| `/v1/restricted/<sha256>.<format>?md5=&expires=` | a paid app's package, served by nginx to a signed link only |
| `/media/…`, `/static/…` | pictures and the stylesheet, served by nginx |
| `/healthz`, `/robots.txt`, `/sitemap.xml` | |

## The JSON service

Everything a `GET` answers is public and may be read from any origin.
Errors are `{"error", "error_description"}` with a 4xx status.

| | |
|---|---|
| `GET /v1/catalog.json` | the whole catalog, exactly the bytes that were signed; `ETag`, 304 on `If-None-Match` |
| `GET /v1/catalog.json.sig` | the Ed25519 signature over those bytes, hex |
| `GET /v1/apps` | the listed apps as cards: `?q=` (words in the name, summary, tags, id, publisher), `category=`, `genre=` (a game's, from the catalog's `game.genre` list), `publisher=`, `price=free\|paid`, `os=`, `sort=updated\|new\|name\|downloads`, `page=`, `per_page=` (24, at most 100) → `{count, page, pages, results: [{id, name, publisher: {id, name}, summary, category, icon, pricing, game, featured, version, updated, systems, url, web_url}]}`; `game` is the catalog's `game` object, `null` on anything but a game |
| `GET /v1/apps/<app id>` | one app exactly as the catalog carries it, plus `publisher_name` and `web_url`; an unlisted app answers by its id |
| `GET /v1/categories` | the store's fixed list in its order: `[{id, name, apps}]` |
| `GET /v1/products` | the shops' live products: `shop=` (`market`, `trade`, `video`, `music`, `books`; required), `kind=`, `genre=`, `q=`, `price_min=`, `price_max=`, `rating=`, `sort=` (the shop's sorts), `page=`, `per_page=` → `{count, page, pages, filters, results: [product]}`; a product is `{id, shop, kind, name, summary, creator, genre, publisher, cover, pricing, rating, sold, views, published, featured, url}` plus `deal`, `goods` (stock, condition, delivery, returns, sku), `offer` (unit, min_order, lead_time_days, samples, origin_country, tiers) or `media` (duration, pages, isbn, language, narrator, series, licence, explicit, sample, companion, chapters, tracks) by its kind |
| `GET /v1/products/<id>` | one product |
| `GET /v1/parcels` | the parcels of what an account bought, with a token that was granted the scope `purchases` (*The buyer is told*): `{as_of, unread, parcels: [{id, name, quantity, seller, state, carrier, tracking, tracking_url, paid_on, shipped_on, delivered_on, return_requested_on, returned_on, news_at, unread, url}]}`, the newest fifty; `state` is `preparing`, `shipped`, `delivered`, `returned` or `cancelled` (refunded before it was sent), `url` the purchase's own page. Never cached |
| `POST /v1/parcels/seen` | `{as_of}` of that answer: everything up to then was shown → `{as_of, unread}` |
| `GET /v1/purchases` | everything an account bought and paid for, with a token that was granted the scope `purchases` (*A person's purchases*): `{purchases: [{order_id, secret, app, name, kind, seller, quantity, amount, currency, status, paid_on, receipt_no, licence_id, licence, cycle, paid_until, valid_until, subscription_status, revoked, revoked_reason, url}], next}`, the newest first, 100 at a time; `before=<next>` is the page after. Never cached |
| `POST /v1/purchases` | `{order_id, secret}` with such a token: a paid order that is on no account yet becomes this account's → `{purchase}`; `not_paid`, `taken` (409) |
| `GET /v1/publishers/<id>` | `{id, name, url, description, web_url, apps: [card]}` |
| `GET /v1/verify/organisations/<id>` | a confirmed organisation, what its public page says: `{id, kind, kind_name, name, mark, country, country_name, register, number, domain, since, until, checked: [text], url}`; 404 for one that is not confirmed, or not any more. No address, and nobody who acts for it (*UltraVerify*) |
| `GET /v1/storage/plans` | what every account has free and what can be bought: `{free_bytes, currency, url, connected, chatcube: {free_file_bytes, paid_file_bytes}, plans: [{gigabytes, bytes, name, monthly?, yearly?}]}` (*Cloud storage*) |
| `GET /v1/storage` | what one account may keep and keeps, with `Authorization: Bearer <access token>` of its sign-in: `{limit_bytes, used_bytes, free_bytes, url, connected, chatcube: {file_bytes}, paid: [{gigabytes, bytes, cycle, paid_until, renews}]}`; 401 without one. Never cached |
| `POST /v1/chatcube/plan-pass` | `{chatcube_id}` with `Authorization: Bearer <access token>` of the account's sign-in → `{plan_pass, paid_until, expires_in}`: a pass (a JWT of the identity tokens' key, good for ten minutes) saying that this account pays for a plan and vouches for that ChatCube ID. A ChatCube relay texts the code that confirms a phone number only for an ID that showed one, and checks it against `GET /oauth/jwks` alone (`Server/ChatCubeRelay/README.md`, *Phone numbers and what an SMS costs*). 402 `plan_required` with `url` for an account that pays for nothing now, 401 without a token, 429 past thirty an hour. Nothing is kept |
| `POST /v1/storage/list`, `folder`, `upload`, `finish`, `cancel`, `download`, `move`, `delete` | an account's files, with a token that was granted the scope `cloud_storage` (*Cloud storage*, *The files*) |
| `POST /v1/storage/share`, `unshare` | the word for one of these files, and taking it back (*Cloud storage*, *A file for somebody else*) |
| `POST /v1/storage/shared` | the link to a file by its word, **without an account** |
| `GET /v1/storage/admin/economics`, `…/hosters`, `…/plans` … | what the cloud storage earns and costs, the hosters' prices and the offers, for the team's application UltraCloud Admin with an operator's session (*Cloud storage*, *What it earns and costs*) |
| `POST /v1/support/…` | the team helps a person: their account, orders, refunds, reports, for the team's application UltraAdminSupport with an operator's session (*Helping people*) |
| `/v1/desk/…` | what the team decides beside people's questions, for the same application: publishers, releases, products, apps, affiliates, ads, payouts, tax, UltraVerify's checks, and the audit log (*The desk*) |
| `GET /v1/publish/key` | `{public_key, trusted_keys}`: the key the catalog is signed with |
| `GET /v1/terms/current` | the publisher terms in force |
| `POST /v1/reports` | `{target_kind: app\|release\|merchant, target, kind, text, reporter?}` → 201 `{id, secret, state}`: the native store's *Report a problem* (`Apps/UltraStore/core/Report.cpp`; the catalog's `market_url` is the root) |
| `GET /v1/reports/<id>/outcome?secret=` | `{id, state, outcome}`: the one line the reporter learns |

Buying - what the store's client asks (`Apps/UltraStore/core/Purchase.cpp`;
the catalog's `payment_url` is the root):

| | |
|---|---|
| `GET /v1/affiliates/programme`, `/v1/affiliates/me…` | the affiliate programme for the UltraAffiliates application (*Affiliates*, *The application*) |
| `POST /v1/affiliates/click` | `{handle, app?, s?}` → `{token, handle, app, days}`: the native store followed `ultrastore://r/<handle>[/<app>]`; the click is recorded as a browser's would be and the token comes back for the checkout's `ref` and `via` (*Affiliates*). 404 for an unknown affiliate or app, or while the programme is off |
| `POST /v1/checkout` | `{app, code?, language?, country?, ref?, via?}` → the order (with `Authorization: Bearer <access token>` of the account's sign-in it is that account's; without, nobody's): `order_id`, `secret`, `amount`, `currency`, `list_price`, `status`, `cycle`, `checkout_url` (`<root>/pay/<order>/`, opened in the browser). 404 `no_such_app`, 400 `free_app`, 503 `not_configured` |
| `GET /v1/orders/<order>?secret=` | the order's state; when paid `licence`, `licence_id`, `receipt_no`, `paid_at`, the `payments`; a subscription's `paid_until`, `valid_until`, `subscription_status`; `revoked` with `revoked_reason` after a refund or a chargeback (no `licence` then) |
| `GET /v1/orders/<order>/receipt?secret=[&no=]` | the receipt of the sale, or of the payment with that number: a page for a browser, text for anything else |
| `POST /v1/orders/<order>/download?secret=&file=restricted/<sha256>.<format>` | `{url, expires}`: a link to one of the app's restricted packages; 409 once the licence is taken back or the subscription ended |
| `POST /v1/orders/<order>/subscription/cancel?secret=` | the buyer ends a subscription |
| `GET /v1/licences/<licence id>` | `{licence_id, app, status, cycle, valid_until, revoked_reason}`: `valid`, `expired` or `revoked` |
| `GET /v1/keys` | `{licence_public_key, environment}` |
| `POST /v1/stripe/webhook` | Stripe's signed events (JSON) → `OK`; 404 while the store has no Stripe account |
| `POST /v1/skrill/status`, `/v1/skrill/recurring` | Skrill's signed reports (form fields) → `OK`; 404 while the store has no Skrill account |

### The catalog

`catalog.json` is the document `Apps/UltraStore/core/Catalog.cpp` reads
([the store's README](../../Docs/UltraStore/README.md), *Catalog*): `schema`
2, `sequence`, `generated`, `trusted_keys`, `market_url` (the root),
`payment_url` (the root) and `licence_key` once the store can sell,
an app's `rating` once somebody reviewed it (*Ratings and reviews*),
`publishers`, `components` (runtimes and libraries) and `apps`, each with its
texts, category, pictures, pricing, visibility and its published `releases`
with their `packages` (`os`, `arch`, `variant`, `min_os`, `format`, `url`,
`size`, `sha256`, `entry`). Pictures and packages are absolute URLs under the
root.

- **Published by itself, and only on a change.** Every decision that can
  change what is public asks for the catalog; the content without the
  sequence and the date is hashed, and a publish that would say the same as
  the last one makes no new catalog. A new one takes the next `sequence`
  (a store refuses a catalog below the one it accepted).
- **Kept as signed.** Each catalog is a row with the exact bytes and the
  signature (`CatalogSnapshot`), served from there, and written to
  `<data>/public/v1/catalog.json` and `.sig` as well.
- **The key** is an Ed25519 seed: `ULTRASTORE_PORTAL_SIGNING_SEED`, or one
  made on the first publish and kept in the database. Its public half
  (`GET /v1/publish/key`, the operator's page) goes into
  `Apps/UltraStore/keys/` so the native store trusts it;
  `ULTRASTORE_PORTAL_TRUSTED_KEYS` announces a key being rotated in.
- **What is in it**: the apps of approved publishers that are not suspended
  and have a published release. A suspension, a withdrawal or a publisher
  suspended takes the app out with the next catalog, and its packages out of
  the public folder.

## From an account to the store

1. **Sign up** (`/account/signup/`): name, email, a password of 8 to 64
   characters (characters of Unicode text, not bytes; `PASSWORD_MIN_LENGTH`
   and `PASSWORD_MAX_LENGTH` in `settings.py`, checked wherever a password is
   chosen, never at a sign-in). A link mailed to the address proves it (two days);
   there is no sign-in before. An address that already has an account gets
   the same answer on the page and a mail to its owner. How often, and what
   it costs a network that asks often: *The account's doors*, below.
2. **Apply for a publisher** (`/console/`): the name buyers see, the
   publisher id (`acme-software`, fixed from then on), a website, a support
   address, a few lines, the terms in force accepted. One publisher per
   account.
3. **The operator decides** (`/operator/`): approve, or reject with the
   reason; the publisher is mailed either way. Later: suspend and reinstate.
4. **Create an app**: its name, its reverse-DNS id (`org.acme.myapp`, fixed),
   its kind (an app, or a runtime / library other apps depend on), and for
   an app a category.
5. **The store listing**: summary, description, category, tags, the icon
   (square, 128 px or more), screenshots (up to eight), licence, links, age
   rating, price (free, one-time, monthly, yearly; a trial), visibility,
   lifecycle. The icon and the screenshots are **saved as soon as they are
   chosen or dropped** on their areas, each by a request of its own, so a
   picture never costs what was typed into the rest of the form. A field
   shows only while it applies (*The pages*). **No release before the
   listing has what a review needs** - a summary, and for an app a
   description, a category, an icon and a screenshot: until then the app's
   page offers *Edit the store listing* where *New release* will be.
6. **A release**: a version, the channel (stable, beta), what's new, the
   exact components it depends on (`org.ultraos.runtime@0.9.410`), and **a
   package per system and processor** - a zip, 7z, tar.* archive or an
   AppImage, with what the store starts inside it (`entry`), the minimum
   system version and the variants (`glibc-2.31`). The upload is hashed as
   it is written, kept under its SHA-256, checked to be the archive its name
   says, and the entry looked up in it. While the release is a draft or has
   changes requested, a package's system, processor, needs and entry are
   **edited in place** (*Edit* in the packages table): the archive stays as
   uploaded, the entry is looked up in it again. Only another file means
   removing the package and uploading again.
7. **Send for review.** Refused while the listing or the release lacks
   something (the page lists it), or new terms are not accepted. The release
   is closed to edits while the review runs; *Withdraw from review* reopens
   it.
8. **The review** (`/operator/releases/<n>/`): the checks the portal makes,
   *Download build* for each package, the listing as buyers will see it, and
   the decision - *Approve and publish*, *Request changes* or *Reject*, the
   last two with the message the publisher reads. An approval is refused
   while a dependency is not published.
9. **Published**: the app is on the store's pages and in the next catalog. A
   published release is never changed - a fix is a new version; *Unpublish*
   takes one out.

Every step is a row in the audit log (`/operator/audit/`), with who did it.

## The pages

Server-rendered Django templates on **Bootstrap 5.3** - its grid, forms,
buttons, cards, tables, alerts, navigation and dialog - with
`static/portal/portal.css` giving them the values of
[the design](../../Docs/UltraStore/design/README.md) (*The look*) and adding
the few things Bootstrap has no component for (an app's icon, the hero, the
screenshot strip, the upload areas). A form's fields get Bootstrap's classes
from one template filter (`{{ field|bs }}`, `web/ui.py`), so no form knows how
the pages look. Bootstrap and Dropzone are in `static/portal/vendor/` as
published (its `README.md` says which versions and how to update them).

`static/portal/portal.js` is the portal's own script, and everything it does
is an addition to a page that works without it:

- **Fields that depend on another field.** A form lists them
  (`DependentFieldsMixin`, `web/forms.py`), the page hides them, and the
  server does not trust the page: a hidden field's value is replaced by its
  value when hidden, and its errors keep nothing from saving.

  | Shown | Only while |
  |---|---|
  | Category (creating an app) | the kind is *Application* |
  | Price, currency, trial days, free updates | the pricing model is not *Free* |
  | Updates until | free updates are *Until a date* |
  | Source url | *Open source* is ticked |
  | Successor | the lifecycle is *Deprecated* |
  | Processor: *universal* | the system is macOS |
  | Processor: *wasm32* | the system is WebAssembly, which takes only *wasm32* and *any* |

- **Forms sent in place.** A picture uploaded or removed, a package added,
  edited or removed: the script sends the form with
  `X-Requested-With: XMLHttpRequest` and the view answers
  `{"ok": true, "fragments": {selector: html}}` - the parts of the page to
  draw again - or `{"ok": false, "error", "errors": {field: [...]}}`, shown at
  the fields while the chosen file stays chosen. A package's upload shows its
  progress. The same addresses answer a browser without the script with a
  redirect and a message.
- **The upload areas** (Dropzone): the icon and the screenshots, dropped or
  picked, each uploaded at once.

| Console address | |
|---|---|
| `POST /console/apps/<id>/icon/` | the icon alone |
| `POST /console/apps/<id>/screenshots/`, `.../screenshots/<n>/delete/` | a screenshot added, removed |
| `POST /console/apps/<id>/releases/<n>/packages/` | a package uploaded |
| `GET, POST .../packages/<n>/edit/` | a package's fields: the dialog's form for the script, a page of its own without it |
| `POST .../packages/<n>/delete/` | a package and its archive removed |

### What a search engine reads

`web/seo.py` says it for every page, in one place, so that a new page is
private until somebody lists it as public:

- **One address for a page.** `{% page_links %}` in `base.html` writes the
  canonical link: the page's own address without a filter, a sort order or an
  affiliate's mark. The pages of a list (`?page=2`) are pages of their own.
  A page that is nobody else's business (the account, the console, the
  checkout), a search, a filtered list, an unlisted app and a page of nothing
  carry `noindex` instead.
- **The name.** The store's pages are *UltraStore* in the title, with a
  description of their own; only the account's host calls itself *ULTRA OS*.
- **`/sitemap.xml`**: the front page, the categories and genres that hold
  something, every listed app and its reviews, the publishers, the shops and
  their products, the news - each with the day it last changed.
- **Structured data**: the front page as a `WebSite`; an app's page as a
  `SoftwareApplication` (a game as a `VideoGame` too) with its category under
  Google's name for it, systems, version, publisher, price, and the rating
  and the reviews **that stand on the page**. Without a review none is claimed:
  Google then shows the page without stars, which is what is true.

### The pictures

**Nothing a page or the catalog publishes is the file that was uploaded,
and nothing is a PNG** (0.20.0, `store/pictures.py`). An icon, a screenshot
and a shop's picture are converted the moment they are saved, whichever
form, command or test saved them (`App.save`, `Screenshot.save`,
`ProductImage.save`):

- the upload is replaced by a **WebP master** of the same name - upright,
  sRGB, without metadata, fitted into its **largest size**: 1024 x 1024 px
  for an icon (lossless), `MAX_PICTURE_WIDTH` x `MAX_PICTURE_HEIGHT` -
  1920 x 1440 px unless set - for a screenshot or a shop's picture
  (quality 90), the size of its detail view; a screenshot
  or a product shown on white loses a transparent ground, an icon keeps
  its alpha. The PNG or JPEG that came in is removed;
- beside it the **variants**, `<stem>-<width>.avif` (quality 60) and
  `.webp` (quality 82; lossless for an icon), at the widths the layouts
  draw the picture at, 1x and 2x, never above the master's own width (which
  is always one of them, and whose WebP is the master itself):

  | Kind | Widths | The slots (portal.css) |
  |---|---|---|
  | icon | 48, 64, 72, 96, 128, 144, 160, 192, 320, 480, 640, 1024 | the console's lists 48, the cards 64, the basket 72, the listing 96, an app's page 160, a shop's card and hero |
  | screenshot | the widths of 130, 220, 260, 340, 440 and 680 px high, and 640, 960, 1280, 1920 wide | the console's thumbnails 130 high; the strip on an app's page 340 high (220 under 800 px); the front page's hero; the **detail view** |
  | shop picture | 72, 144, 320, 480, 640, 960, 1280, 1920 | the gallery's thumbnails 72, its main picture ~520, the detail view |

  Two widths closer than 6 % are one file. AVIF is written when the
  server's Pillow has it (the wheels since 11.2); WebP always;
- what was written is kept on the record (`App.icon_variants`,
  `Screenshot.variants`, `ProductImage.variants`): the master's name, its
  size and each file's format, width, height and name. A picture that does
  not decode keeps its file and has no variants; its pages show the file.

The pages draw a picture with `{% picture %}` (`web/pictures.py`, `{% load
portal_pictures %}`): a `<picture>` with an AVIF and a WebP `<source>`, the
`srcset` in widths and the slot's `sizes` - a fixed slot's width, or for the
strip the width its height gives the picture's own shape - so the browser
fetches the one file that fills the slot at the screen's density; the
`<img>` is the WebP closest above the slot, with the picture's width and
height so the page does not move while it loads.

**The detail view.** A screenshot on an app's page, in the console's
listing and in the operator's review, and a shop's picture in its gallery,
is a link (`{% zoom %}`) to the largest WebP - what a browser without the
script opens. With the script (`portal.js`) the link opens the picture in a
viewer at the window's size, the browser choosing among the detail sizes up
to the largest size; the arrow keys, a swipe and the buttons go to the other
pictures of the strip, Escape or a click beside the picture closes it. In a
shop's gallery a thumbnail makes its picture the main one, and the main one
opens the viewer.

**The catalog** names the WebP as well: `icon` is the smallest WebP at
least 256 px wide, each of `screenshots` the one at least 1920 px wide (or
the widest), and every file is listed in `icon_variants` and
`screenshot_variants` (`format`, `width`, `url`), the lists the native
store's catalog already reads ([the store's README](../../Docs/UltraStore/README.md)).

**What was uploaded before 0.20.0** is converted once by `ultrastore-portal
pictures`, which publishes the catalog afterwards; it does nothing for a
picture converted already, and `--again` makes every picture's variants
anew (after the sizes changed), keeping the masters.

## Ratings and reviews

An app has stars and what people say about it (`reviews/`, `web/reviews.py`):
on its page the average, how many gave how many stars and the most helpful
reviews; all of them on `/apps/<id>/reviews/`, by helpfulness, newest first or
the critical ones (three stars and fewer), one star's rows with `?stars=`; the
average on the cards, and *Best rated* among a list's orders.

- **Who.** A signed-in account, once for each app; it changes or deletes its
  review whenever it likes. Not the app's own publisher and not the store's
  staff. An app that is only for buyers is reviewed by who paid for it.
  Whoever paid is marked *Verified purchase*; whether somebody used a free app
  is not checked, and the page says so beside the figures - European law
  wants the reader told.
- **What.** One to five stars; a line, a text and the name to sign with,
  which starts as the first name and an initial. Never the address. The app's
  version of that day stands beside it.
- **The figures are counted, never typed.** `App.rating_avg` and
  `rating_count` are written by `reviews/services.py` from the reviews on the
  page and by nothing else: no form, no command, and the admin site only shows
  them.
- **The publisher answers** on the console's *Reviews* page, beside those of
  its products, and can change or empty the reply. It cannot take a review
  away; it can report it, as anybody can.
- **A reported review** is a report like any other (`target_kind` `review`,
  *What waits for the operator*) and leads to `/operator/reviews/<n>/`. Who
  handles reports takes a review off the page with a reason, and puts it back.
  The writer gets the reason by mail and reads it on the app's page, and
  neither writes a second one nor deletes it to start over. Both decisions are
  in the audit log.
- **An account erased** leaves its stars, signed *Former user*.
- **The catalog** gets the ratings once a day (`reviews maintain`, *The
  timers*), not with every star: each new catalog is one every machine
  fetches. `GET /v1/apps/<id>` says today's. The desktop store shows them and
  opens the page here to read or write a review.

## Buying

Off until it is configured: without `ULTRASTORE_PORTAL_PAYMENT_PROVIDER` the
store shows the prices, sells nothing and names no payment service in the
catalog (the native store then sends *Buy* to the publisher's page).
`/operator/` and `/operator/orders/` say what is missing.

**A purchase, end to end.**

1. An order is opened - by the UltraStore app (`POST /v1/checkout`), or on
   the app's page (*Buy on the web*, which asks for an email for the
   receipt). It is priced from the listing; its id names it to the
   provider, its secret is the buyer's. **An order knows the account that
   bought when it is told** (`Order.buyer`, 0.11.0): whoever is signed in
   on the buy page; the person of the access token a client sends as
   `Authorization: Bearer` with the checkout (a token that is not good is
   no error - the order is nobody's, as before); and a guest's order
   becomes the account's when its owner opens it signed in with the
   address it was bought under. The order is still reached by its secret,
   and its JSON says nothing of who bought.
2. The buyer's browser opens `/pay/<order>/` and is sent on to the payment
   provider's page - a Checkout page of Stripe's, or a form posted at once to
   Skrill - with the order's reference, the amount, and where to come back to.
3. The provider reports to the portal, server to server, and signs it. The
   signature, the amount and the currency are checked against the order; a
   payment that went through pays it: the licence is issued, the receipt
   numbered, the buyer mailed. A repeat changes nothing, a forgery is refused,
   another amount is noted on the order and pays nothing. **The browser coming
   back proves nothing and pays nothing.**
4. The UltraStore app polls the order with its secret, keeps the licence and
   fetches the package through a signed link. A web buyer lands on
   `/orders/<order>/?secret=` - the licence (also as `licence.ulic`), the
   receipt, a download per system - and gets that link by mail.

**The licence** is `ULIC1.<payload>.<signature>` (`billing/licence.py`): the
licence id, the app, the order, the day, what the purchase includes
(`updates`: the listing's update period when the order is paid) and for a
subscription the day it is valid until, signed Ed25519 with the store's
licence key (`ULTRASTORE_PORTAL_LICENCE_SEED`, or one made on the first sale
and kept in the database). The catalog carries the public half
(`licence_key`); the store and an app verify the token offline.

**The download link.** A paid app's packages without a trial are laid out
under `v1/restricted/`, which nginx serves only to a link the portal signed
(`secure_link_md5`, `ULTRASTORE_PORTAL_RESTRICTED_SECRET` - the same value
in `deploy/nginx.conf`), for ten minutes. A paid app *with* a trial keeps
its package public: the trial installs the same build, and the licence
gates what the trial lacks.

**A subscription** is an app priced monthly or yearly: the provider's
recurring billing. The first report pays the order and sets the paid
period; the licence is valid until that plus the grace days
(`ULTRASTORE_PORTAL_GRACE_DAYS`, 7), in which the provider retries a failed
renewal. Each renewal it reports starts the next period where the paid one
ends and re-issues the licence under the same id; a failed one marks the
subscription `failing`, a cancelled one `cancelled`. The buyer cancels from
the store's app or the order's page (the provider is told through its API);
the licence lasts until the paid period ends.

**Refunds and chargebacks.** The operator refunds from the order's page
(`/operator/orders/<n>/`): the latest payment that has something left, whole
or in part, through the API of the provider it was paid through. The licence
is taken back when everything paid is refunded, when the running period of a
subscription is refunded whole, or when the operator says so; a partial
refund leaves it. A chargeback takes it back at once. A licence taken back
is no longer handed out, its downloads are refused, and
`GET /v1/licences/<id>` answers `revoked`.

**Whoever has no licence any more is not charged any more** (0.23.0). Taking
a subscription's licence back ends its recurring payment at the provider in
the same step, whether a refund, a chargeback or the operator took it.
Does the provider not answer, the refund stands, the order says so
(*Buyers who may still be charged* on `/operator/`), and it is asked again:
from the order's page, and in every daily maintenance (*The timers*).
Until 0.22.0 the recurring payment was left running; the update marks the
subscriptions that were refunded or charged back before, and the first
`money maintain` ends them. In the same spirit:

- a renewal that arrives after the licence was taken back, and an order paid
  a second time (two tabs), is given back at once, by itself;
- a buyer who disputes a payment at the bank is charged no more; the licence
  stays until the dispute is lost;
- a refund made on the provider's own pages is taken into the books, with
  everything that follows from it;
- what the provider refuses is written on the order and mailed to nobody: the
  operator's pages show it.

**The store's fee and the publisher's share** (0.7.0). The store keeps a
fee of every payment - **15 %** of what the buyer paid
(`ULTRASTORE_PORTAL_STORE_FEE_PERCENT`), to the cent, half up - and the rest
is the publisher's share. The split is written on the payment when the money
moves (`Payment.fee_percent`, `store_fee`; `billing/split.py`) and never
reckoned again: a fee changed in the settings changes later sales only. A
refund or a chargeback gives the fee back in the proportion of the money
given back - half of a payment refunded returns half of its fee, and the
last cent of a payment returns whatever of its fee is left, so a payment
refunded in parts nets to nothing for the store and for the publisher. A
renewal is split like a sale. `/console/sales/` shows each payment with the
fee and the share and, per currency, *Your share*; the operator's order page
shows the same with the percentage each payment was sold under. Payments
recorded before 0.7.0 get the split when the database is migrated, at the
fee configured then. Since 0.9.0 the tax comes out first and the fee is
reckoned on the net (below). **Not in the split:** the payment provider's
fee.

**Tax and invoices** (0.9.0, `billing/tax.py`). The store is the seller, so
it owes the VAT and writes the invoice. **Off until the seller's details are
configured** - `ULTRASTORE_PORTAL_SELLER_NAME`, `SELLER_ADDRESS` (lines
separated by `|`), `SELLER_VAT_ID` and `SELLER_COUNTRY`: without all four a
payment carries no tax and no invoice, as before, and `/operator/tax/` says
what is missing.

- **The price includes the tax.** A buyer pays the listed price wherever
  they are; the tax is taken out of it. Of 19.90 at 19 %, 3.18 is tax
  (19.90 x 19 / 119) and 16.72 is net; the store's fee is 15 % of the net,
  2.51, and the publisher's share 14.21.
- **The rate is the buyer's country's on the day the money moves** - the
  rule for digital services sold to consumers in the EU. The country comes
  with the order: the buy page asks for it, a client sends `country` with
  `POST /v1/checkout` (the native store does: its Settings' country, else
  the signed-in account's, else the region of the system's language); with
  none, it is the seller's. A country outside the
  EU is charged no EU tax and the payment says so.
- **The rates are the operator's data** (`VatRate`: a country, a
  percentage, the day it counts from), kept on `/operator/tax/`, where a
  rate for the same country and day replaces the one there and a rate for a
  later day is a change to come. `ultrastore-portal money seed-rates` loads
  a starting table of the 27 standard rates, each marked *to be checked* -
  **check them against the European Commission's table before selling**;
  the sources consulted when it was written disagreed on two countries. An
  EU country with no rate is charged the seller's and the payment says so;
  the tax page counts such payments and lists the countries without a rate.
- **An invoice for every payment, a credit note for every refund and
  chargeback**, in one series without gaps: `<INVOICE_PREFIX><year>-000001`,
  counted per year under a lock. Each is a copy of what it says as it stood -
  the seller, the buyer's address and country, the net, the rate, the tax,
  the total - so what the seller is called next year changes no invoice. A
  credit note names the invoice it takes back and returns the tax in the
  proportion of the money. The buyer's *Receipt* link shows the invoice
  where there is one (`GET /v1/orders/<id>/receipt`, as a page or as text);
  the order's JSON names it (`payments[].invoice_no`).
- **A quarter's figures** by the buyer's country and the rate - net, tax and
  total, from the invoices and credit notes written in it - are on
  `/operator/tax/` and from `ultrastore-portal money quarter <year> <1-4>`:
  what the one-stop-shop return asks for.

**For the tax adviser before the first sale, and not built:** a business
buyer's VAT id and the reverse charge; the two pieces of evidence the
one-stop shop asks for a buyer's country (the portal keeps the one the buyer
gave); the taxes of countries outside the EU; reduced rates; and whether the
invoice's wording is enough where the store is established.

**Payouts** (0.9.0, `billing/payouts.py`). A payout gathers what the store
owes a publisher in one currency:

- a sale's or a renewal's share is due `ULTRASTORE_PORTAL_PAYOUT_HOLD_DAYS`
  (30) after it was paid - the time in which it is most likely given back;
  a refund's or a chargeback's comes off at once;
- **of the marketplace's goods the days count from the delivery** (0.30.0,
  *When goods are there*, below), so nobody is paid for a parcel that is still
  under way, or that was never marked sent; what is given back of them before the share is paid out waits
  with it, instead of coming off what other sales brought;
- a sum under `ULTRASTORE_PORTAL_PAYOUT_MINIMUM` (0.01), or under nothing,
  makes no payout and is carried: what is given back after a payout comes
  off the next one, and nobody is asked for money;
- a payment is in one payout and no more.

**The portal moves no money.** *Make the payouts* on `/operator/payouts/`
(or `ultrastore-portal money payouts [--until YYYY-MM-DD]`, by default for
the last day of last month) writes them; each says what to pay and where -
the publisher's payout details as they stood. The operator pays it at the
bank or the provider and marks it paid with the transfer's reference, which
is refused empty. The publisher's owner says where the share goes on the
publisher profile (the account holder and IBAN, with
the legal name and a VAT id) - the owner alone: another member neither sees
nor changes it. `/console/sales/` shows what is not paid out yet and every
payout, and which share waits because the parcel is not marked sent or not
delivered; `/console/payouts/<n>/`
is its statement, payment by payment.
**Not built:** paying through the provider's own interface, and the tax
document a payout is to the publisher (a self-billed credit note) - the
statement says it is not one.

**When goods are there** (0.30.0, `billing/parcels.py`). A buyer sends goods
back only once they have them, so the days in which a sale is most often given
back begin with the delivery - for the seller's share and for an affiliate's
commission alike. The seller marks a parcel sent and delivered on
`/console/deliveries/`, each once. **What was never marked sent is never paid
out**, neither the share nor the commission: nobody is paid for goods they
did not ship, and a seller who forgot to mark a parcel is paid once they do.
The console says so where it counts - *not marked sent* beside the sale, and
a line above the deliveries. One that was sent and never marked delivered
counts as delivered `ULTRASTORE_PORTAL_DELIVERY_ASSUMED_DAYS` (30) after it
was sent. Goods refunded in full before they were sent are settled with the
refund: the share and what was given back leave together, and nothing is
paid. A return the buyer asks for has the
same days from the request to come back and be refunded. A trade offer has no
delivery the store knows of and counts from the payment. A share or a
commission that waited when the update came follows the rule; what is in a
payout stays in it.

**When the place the money goes to changes** (0.30.0, `billing/paid_to.py`,
for publishers and affiliates alike). Whoever gets into somebody's account
wants the money sent elsewhere, so a change of the payout details - or of an
affiliate's Skrill address - does three things, wherever it was made, the
admin site included:

- **A mail** to the publisher's owners, or to the affiliate, at the address
  of their *account*: nobody can change that one from inside the account,
  as they could the publisher's support address. It shows what it was and
  what it is, all but the last four digits hidden, and says what to do if it
  was somebody else. A mail that cannot go out does not undo the change and
  is in the log.
- **No payout for `ULTRASTORE_PORTAL_PAYOUT_DETAILS_HOLD_DAYS`** (7; 0: no
  waiting), the time to read it and put the details back - which waits
  again. A payout made before keeps the details it was made with and is
  paid; one that was made without any is not marked paid in these days, as
  it would go to the new ones. Payouts are monthly, so a run that passes
  somebody over writes its day down, *Waiting* on the operator's payout page
  shows who and until when, and the daily maintenance (*The timers*) makes
  that payout up once the days are over.
- **A line in the audit log**, `publisher.paid_to` or `affiliate.paid_to`,
  with what changed but not the details.

Spaces and line ends alone are no change, and what an affiliate gives when
applying does not wait: nothing is earned yet.

**Who sees what.** The operator sees the orders with the buyer's address;
a publisher sees what its apps sold (`/console/sales/`: every payment and
reversal with its split, the net and its share per currency), never who
bought.

**The test provider.** `ULTRASTORE_PORTAL_PAYMENT_PROVIDER=test` (refused
without `ULTRASTORE_PORTAL_DEBUG=1`) puts a page with *Pay*, *Let the
payment fail* and *Cancel* where the provider's is; the button sends a
report through the code every provider's goes through, so a developer's
machine sells end to end with no money moving.

### Payment providers

Every provider is one module of `billing/providers/` behind the same
interface (`base.py`, `Provider`), and nothing outside that folder knows
which one the store sells through:

| What the portal needs | `Provider` | Stripe | Skrill |
|---|---|---|---|
| the buyer on the page that takes the money | `hand_off(purchase)` | a Checkout Session, the browser sent to its address | a form posted to Quick Checkout |
| what happened to the money | a `Report` read from the provider's own address: `paid`, `pending`, `cancelled`, `failed`, `renewed`, `renewal_failed`, `ended`, `disputed`, `chargeback`, `refunded`, `refund_failed` | `/v1/stripe/webhook`, signed (`Stripe-Signature`), at most five minutes old | `/v1/skrill/status` and `/v1/skrill/recurring`, signed (`md5sig`) |
| money given back | `refund(payment, …)` | `POST /v1/refunds` | the refund API |
| nobody charged any more | `end_recurring(recurring)` | the subscription cancelled at once | the recurring payment cancelled |
| what is wrong with the set-up | `missing()`, `problems()` | the settings; the webhook endpoint and its events | the settings |

`billing.apply(report)` is the one place a report changes an order, a basket
or an advertising top-up. **Another provider** is a module with those four
methods, its entry in `providers/__init__.py`, an address in
`api/billing.py`, and its name in `settings.py`; the orders, the licences,
the invoices, the refunds and the pages stay as they are.

**Changing the provider** is `ULTRASTORE_PORTAL_PAYMENT_PROVIDER`. An order
keeps the provider that has its money: renewals, refunds and the end of a
subscription go to that one, and its address goes on answering while its
settings are there. So the settings of the provider before **stay until its
last subscription is over**; without them those can neither be refunded nor
ended here. An order that is still open is paid through the new one.

**Setting Stripe up:**

1. In Stripe, make a **restricted key** with these rights and no others:
   Checkout Sessions, Charges and Refunds, and Subscriptions *write*;
   Invoices and Webhook Endpoints *read*. (Stripe's answer to a request it
   refuses names the right that is missing; the log has it.) It is
   `ULTRASTORE_PORTAL_STRIPE_SECRET_KEY` (`rk_…`; a secret key, `sk_…`, works
   too and may do everything).
2. Add a **webhook endpoint** `<BASE_URL>/v1/stripe/webhook` with the API
   version `2026-12-16.endive` and these events: `checkout.session.completed`,
   `checkout.session.async_payment_succeeded`,
   `checkout.session.async_payment_failed`, `checkout.session.expired`,
   `invoice.paid`, `invoice.payment_failed`, `customer.subscription.deleted`,
   `charge.dispute.created`, `charge.dispute.closed`, `refund.created`,
   `refund.failed`. Its signing secret is
   `ULTRASTORE_PORTAL_STRIPE_WEBHOOK_SECRET` (`whsec_…`).
3. `ULTRASTORE_PORTAL_PAYMENT_PROVIDER=stripe`, restart, and
   `ultrastore-portal money provider`: it asks Stripe and names what is
   missing or wrong.
4. The daily timer (*The timers*): it asks Stripe again to end what it did
   not end.

A key with `_test_` in it is Stripe's test mode: no real money moves, and
the JSON service answers `environment: sandbox`.

**Not exercised against Stripe or Skrill themselves.** Both are written to
the providers' published interfaces and tested against stand-ins that sign
and answer the documented way. The first meeting is a run in test mode: one
purchase, one renewal, one refund, one cancelled subscription. Until that
run, treat the field names and the calls as unproven.

## One sign-in for every service

A person registers once. Every shop and service then sends them to the
account to sign in, and learns from the account who they are - the way
"Sign in with Google" works, by the same protocol, **OpenID Connect**. The
service never sees the password; what it gets is a short signed statement
(the identity token) and, if it asked, an access token.

**The address.** `ULTRASTORE_PORTAL_ACCOUNT_URL` is the account's root and
the **issuer** every token names.

| | |
|---|---|
| unset | the account lives under the store's root as before (`<root>/account/…`), the provider's endpoints under `<root>/` - a developer's machine, and any installation that does not set it |
| `https://account.ultraos.eu` | a second host this same application answers. It has the account's pages at its root and the provider's endpoints, and nothing of the store; the store's host has no password page any more and signs people in through the account like any other service (`identity/sso.py`: its client is `ultrastore`, registered by itself) |

Set it **before the first service is registered and never change it**: the
issuer is inside every token and in every client's configuration. Each host
keeps its own session cookie; none is shared across `ultraos.eu`, so no
other host under that name is ever sent a session - and under https they
are `__Host-` cookies, which no other host under that name can set either.
Neither host is told to trust the other's forms.

**What a service does** (any OpenID Connect client library does it from the
first address alone):

| | |
|---|---|
| `GET <issuer>/.well-known/openid-configuration` | what the account can do, and where. Beside the standard fields, three of ours: `ultraos_signup_page` (where a person registers), `ultraos_account_page` (the profile) and `ultraos_account_api` (`<issuer>/v1`) - what the UltraAccount application opens and asks |
| `GET <issuer>/oauth/jwks` | the public keys the identity tokens verify with |
| `GET <issuer>/oauth/authorize?response_type=code&client_id=&redirect_uri=&scope=openid+profile+email&state=&nonce=&code_challenge=&code_challenge_method=S256` | the person is sent here; they sign in if they are not, agree if the service is not one of ours, and come back to `redirect_uri` with `code`, `state` and `iss`. Also read: `prompt` (`none`, `login`, `consent`, `select_account`, `create` - *Which account*), `max_age`, `login_hint` |
| `POST <issuer>/oauth/token` | `grant_type=authorization_code`, `code`, `redirect_uri`, `code_verifier` → `access_token`, `id_token`, `expires_in`, `scope`, and `refresh_token` when `offline_access` was granted; `grant_type=refresh_token` for the next set. A server names itself with its secret (HTTP Basic, or in the form); an application or a page has no secret and proves itself with the code verifier |
| `GET <issuer>/oauth/userinfo` | the person, for `Authorization: Bearer <access token>` |
| `POST <issuer>/oauth/introspect` | `token=` → `{active, sub, scope, client_id, exp, …}`: for a service that is handed other services' tokens - the chat's relay asked by the chat's application - and is registered as one |
| `POST <issuer>/oauth/revoke` | a token given back |
| `GET <issuer>/oauth/logout?id_token_hint=&post_logout_redirect_uri=&state=` | the service signs the person out at the account. With the identity token of that sign-in it happens at once; without it the person is asked first |

**Which account.** A browser can be signed in to several accounts at once,
as with the large mail services (`identity/sessions.py`). Signing in as
someone else where a person is signed in **adds an account**: the first
one's sign-in does not end, it waits beside the new one, and the browser
acts as the one that signed in last. `/account/choose/` is the chooser:

| | |
|---|---|
| an account signed in here | go on as it - no password, because it gave its own in this browser and that sign-in has not ended |
| *Use another account* | the sign-in page; the account is added |
| *Create an account* | the sign-up page; the new account is added once its address is confirmed |
| *Sign out of all accounts* | every sign-in of this browser ends, and the services that followed them |

A service's request goes by the chooser when it says so
(`prompt=select_account`), and without being asked once **more than one
account is signed in** - a request that names none cannot know which is
meant. `prompt=none` shows no page and takes the account the browser acts
as. With nobody signed in the chooser is the sign-in page, whose *Create an
account* takes the request along. The consent page names the account and
has *Use another account*.

`prompt=create` (OpenID Connect's *Initiating User Registration*) starts at
the sign-up page instead: the person registers, **opens the mailed link in
the same browser**, and is back at the service's request signed in to the
new account - beside whoever was signed in before. This is how the
UltraAccount application's *Create an account* ends with the application
signed in. `prompt_values_supported` in the discovery document lists all
five.

The browser cannot always go back by itself: the mail is read on a phone,
the mail program opens another browser, or the link is opened after the
application stopped waiting (half an hour; the way back from the sign-up
is good that long). So the mailed link carries the name of the service the
sign-up was started from, the mail says to open it in the browser that
registered, and where it is opened elsewhere the address is confirmed and
the page says what is left: **go back to the service and sign in there** -
never the store's console with the application none the wiser. The *Check
your mail* page of the browser that registered has *Sign in here to go on*
for the same case.

What keeps it honest:

- The way back from the chooser, the sign-in page and the sign-up page
  carries a note the account signed when it sent the person there, and the
  request goes on only for what they did **after** it - gave a password,
  confirmed a new address, or picked an account. Opening the way back by
  hand leads to the same page again.
- An account waiting beside another is good only while its sign-in record
  is: a new password, a closed account, a service's sign-out end it, and it
  is gone from the chooser. At most five accounts a browser; a sixth signs
  out the one waiting longest.
- Switching starts the browser's session afresh, so a consent page left
  open under one account cannot be answered as another.
- Where a person goes on after any of these pages is a path of the
  account's own host and nothing else.
- With two hosts the store keeps the sign-in it was given: its *Sign out*
  ends that account's sign-in, the account's *Sign out* ends them all.

**Scopes and claims.** `openid` (required) gives `sub`; `profile` adds
`name`; `email` adds `email` and `email_verified`; `offline_access` adds a
refresh token; `recovery_keys` lets the service keep and remove the
person's recovery keys (*Recovery keys*; a client must be registered for
it); `cloud_storage` lets it read, store and delete the person's files
(*Cloud storage*; registered for it likewise); `affiliate` lets it read and
change the person's affiliate profile (*Affiliates*, *The application*;
likewise); `verify` lets it show and change what is proven of the person
(*UltraVerify*, *The application*; likewise). `age_16`, `age_18`,
`verified_name` and `organisations` are what UltraVerify confirmed, and are
told differently from the others, at `/oauth/userinfo` alone (*What a service
is told*). The identity token carries the name and the address too, with `iss`,
`aud`, `exp`, `iat`, `auth_time`, `nonce`, `sid` (the sign-in) and `at_hash`,
signed RS256.

**Who a person is to a service** (`sub`). Our own services (`trusted`) all
see the same subject for a person, so cloud storage and the chat know they
have the same customer. Every other service gets a subject made for it
alone, so two of them cannot compare notes. It is never the account's own
number, and it never changes.

**Registering a service.** In the admin site (*Clients*), or:

```
ultrastore-portal oidc client ultracloud --name UltraCloud --trusted \
    --redirect-uri https://cloud.ultraos.eu/callback --post-logout-redirect-uri https://cloud.ultraos.eu/
ultrastore-portal oidc client chatcube --name ChatCube --trusted --public \
    --redirect-uri http://127.0.0.1/callback --scopes "openid profile offline_access"   # asked for each time: it is on the person's machine
ultrastore-portal oidc client chat-relay --name "Chat relay" --resource-server --redirect-uri https://chat.ultraos.eu/unused
ultrastore-portal oidc clients | issuer | rotate-key | retire-key <kid> | cleanup
```

A server's secret is printed once, when it is made (`--new-secret` makes
another); only its hash is kept. `--public` is an application or a page
that cannot keep one. A redirect address is `https`, matched exactly - or
`http://127.0.0.1/…` for an application on the person's own machine, which
stands for whatever port it got (UltraNet's `UltraNetOAuth2.h` signs in
that way). `--trusted` is one of ours: no consent page - **except for an
application on the person's own machine, which is asked for every time**,
ours or not: anything running there can claim to be that application, and
only the person can say it is the one they started. Every registration is a
row in the audit log.

**What is refused, and what is taken back.**

- Only the code flow; PKCE with S256, always for a client without a secret.
  No implicit flow, no password grant, no request objects.
- An unknown client or return address is told to the person and sent
  nowhere; every other mistake is told to the service at its own address.
- A code is good once and for two minutes. Shown twice, it takes back what
  the first showing got. A refresh token is spent by its use; shown twice,
  its whole grant ends. A refresh may ask for less than was granted; the
  next one has the whole grant again.
- `prompt=login` means the password, typed after the account asked: the way
  back from the sign-in page carries the account's signed note of when it
  asked, and only a sign-in newer than the note goes on.
- A thing named twice in a request (two return addresses, say) is refused.
- Guessing at a client's secret is slowed down, by the client that is
  named. A refused code or token is not counted: nobody guesses 256 random
  bits, and counting them would let anyone shut a service's sign-in.
- Codes, tokens and secrets are stored as their SHA-256, never as handed out.
- A new password ends every grant and every other sign-in, wherever it is
  set - the account's pages, the admin site, the command line. An account
  switched off has no good tokens, and neither has a client switched off.
- On their account's page a person sees the services they signed in to, with
  what each was told - ours that hold a refresh token included - and takes
  the access back.
- The mailed confirmation link proves the address once and signs in only
  then, and never replaces whoever is signed in - except in the browser
  the account was just made in (its session says so, and only the sign-up
  form writes that), where the new account is added beside them.
- Signing out at the account signs every account of the browser out, and
  the store with them; the store's *Sign out* ends the sign-in it followed.

**The keys.** The identity tokens are signed with an RSA key of 2048 bits:
a PEM file (`ULTRASTORE_PORTAL_OIDC_KEY_FILE`), or one made on first use and
kept in the database. `oidc rotate-key` makes a new stored key the signer
and keeps the old one published until `oidc retire-key`. The secret the
subjects are derived with (`ULTRASTORE_PORTAL_OIDC_SUBJECT_SECRET`, or made
once and kept in the database) must never change, and belongs in every
backup: without it every service sees every person as a stranger.

**Not yet.** Written to the OpenID Connect Core, Discovery and RP-Initiated
Logout texts and RFC 6749, 7636, 7009, 7662, 8252 and 9207, and tested
through its own endpoints. One independent review of the code was made
and what it found is fixed, each finding with a test; it is **not yet run
against the OpenID Foundation's conformance suite and not reviewed from
outside the project** - both before a service that is not ours is let in.
Also not built: passkeys, telling a service's server that a person signed
out (back-channel logout), a service registering itself. The admin site
(`/admin/login/`) signs in here like everything else, in either mode, and a
second factor is asked for wherever a password is taken (*Two-factor
sign-in*).

## The account's doors

Three pages take an e-mail address from anybody and send it a mail - making
an account (`/account/signup/`), the confirmation link again
(`/account/resend/`), a new password (`/account/password/reset/`) - and the
first also writes an account into the database. Each used to be limited to a
few an hour for one address and one of the portal's worker processes, counted
in that process's memory: three times as many in practice, none at all from
the next address, and nothing that kept somebody from mailing one victim all
day or filling the table with accounts. Now they are counted in the database
(`accounts.Counted`: what, a keyed digest of the network or the address,
when; two days long), the same for every worker (`accounts/shield.py`):

- **Five mails to one address in a day**, the three doors together, whoever
  asks - counted by the address typed, whether or not it is anybody's, so the
  answer does not tell (`ACCOUNT_MAILS_PER_ADDRESS_PER_DAY`).
- **A household's requests are free**: five in an hour for one network - an
  IPv4 /24, an IPv6 /56 - the three doors together
  (`ACCOUNT_REQUESTS_FREE_PER_HOUR`). A person who makes an account notices
  nothing.
- **Then each costs a puzzle** - the one ChatCube's relay asks before it
  makes an ID (*UltraShield*, `Server/ChatCubeRelay/README.md`): a nonce with
  `SHA-256( SHA-256(challenge) || nonce )` starting with so many zero bits.
  Eighteen to start (a quarter of a million tries: a tenth of a second for a
  computer's browser, a second for a phone's), a bit more each time the
  network's requests past the free ones double, twenty-four at most. The
  page's script asks for it when the form is sent (`POST /account/shield/`
  with the door and the address → `{bits, challenge, algorithm, expires_in}`,
  or `{bits: 0}`), solves it (`static/portal/shield.js`, SHA-256 written out:
  the browser's own answers through a promise, far too slowly) and sends the
  form with `shield_challenge` and `shield_nonce`. A browser without scripts
  is told that it needs them - only then, which is only for a network that
  asked often.
- **And an end**: sixty requests for one network in an hour
  (`ACCOUNT_REQUESTS_MOST_PER_HOUR`). Three hundred in an hour from all
  networks together (`ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL`) and every request
  costs the starting puzzle.

The puzzle is a price, not proof of a person: a computer solves it, a larger
one faster. Its challenge is the portal's signed word - for which door and
address, how hard, for ten minutes - under a key made from `SECRET_KEY`, so
every worker checks what any of them handed out and nothing is kept for it; a
solved one is good for that door and that address alone. A form that is wrong
costs nothing: only one that would send a mail is counted.
`deploy/nginx.conf` holds all of these pages to one request a second from one
address before they reach the portal.

**Signing in** is counted there too:

- **Ten tries in a quarter of an hour for one network at one account**
  (`SIGNIN_TRIES`), as before - but for the network, not the address, and in
  the database, where it had been one worker's memory.
- **An account that has had wrong passwords from anywhere** - five in an hour
  (`SIGNIN_FREE_FAILURES`), from however many networks - costs every further
  try the puzzle, a bit harder each time the wrong ones double. It is never
  locked: a stranger's guesses cannot keep the owner out, whose browser
  computes for a moment, while the stranger computes for every guess. A
  sign-in's puzzle is good once.
- **A network that gets many passwords wrong**, whichever accounts - twenty
  in an hour (`SIGNIN_NETWORK_FREE_FAILURES`) - costs the same, and at two
  hundred (`SIGNIN_NETWORK_MOST_FAILURES`) is refused for the hour.

What is no wrong password - an address not confirmed yet, a field left empty
- is not counted as one. The second step of a sign-in (the code), turning the
second factor on and off, and leaving an account keep their ten (five) tries
in a quarter of an hour, counted the same way. So does the sign-in of the
team's applications (`POST /v1/operators/signin`), without the puzzle: those
are programs, not pages.

**Every other limit** - so many times in a stretch of time for one address:
orders, reports, reviews, quotes, affiliate links, codes and texts, uploads,
shared files, recovery keys, advertisement events (`too_many` in
`web/utils.py`), the wrong secrets of a service at the sign-in service and
the burst of clicks on one advertisement - is counted in the same table
(`shield.over`). They had been counters in each worker's memory: as many
times the limit as there were workers. Three things to know:

- **The address is counted as itself** here, not its network, and the limits
  are the numbers they were.
- **What is refused leaves no row.** The count is read first and a row
  written only for what is allowed: a flood costs one read a request and
  writes at most the limit's rows for an address in the window. Requests
  that arrive in the same instant, one for each worker, can each be the last
  one allowed. Rows a limit no longer looks back to are removed as it is
  asked, and all of them after two days.
- **A try the API refuses stays counted.** A request of the API that is
  refused writes nothing (`route` in `api/feedback.py` rolls it back), which
  would take its count away too: what it counted is written again after.

Each of these limits now costs a read, and a write when it lets the request
through - also on requests that only read before (a shared file, a QR code).

## A person's purchases

What a person bought follows their account to every machine they sign in
on. `GET /v1/purchases` (`api/purchases.py`) answers the native store with
the paid orders of the account whose access token it sends, under the scope
`purchases` that the desktop's client has had since the parcels. The orders
are those made signed in, and those made signed out with the account's own
verified address - the rule of the parcels.

- **The licence is the order's**, signed as it was issued; the store checks
  it with the catalog's `licence_key`. It is empty once it was taken back.
- **The order's secret comes with it**, so the second machine is worth as
  much as the first: it asks for the order again (a renewal, a refund),
  downloads a paid app's packages and ends a subscription as described
  under *Buying*. That is why the answer goes to a token with the scope
  alone, never to a browser's session, and is never cached.
- **An order that is nobody's** - bought signed out, under another address
  or none - is put on the account with `POST /v1/purchases` and the order's
  secret, which only the machine that bought it holds. It is written once
  (`order.claim` in the audit log); an order on another account stays there
  (`taken`).
- **Machines are not counted.** A licence works on each machine the person
  signs in on, and stays on one they sign out of.

## Recovery keys

An application whose data only its owner can open - UltraAuthenticator's
vault is encrypted with a key made from the master password - has no
"forgot password" of its own. It splits a **recovery key** in two, keeps one
half in its own file and leaves the other with the person's account. The
account gives its half back for a six-digit code mailed to the account's
verified address. Neither half opens anything alone: the portal never sees
the application's file (`identity/recovery.py`, `api/recovery.py`;
`Docs/UltraAccount/README.md` for the application's side).

**The desktop's client.** The applications on a person's machine are one
client, `ultraaccount`, made by the migration that brings the tables
(`identity/migrations/0002_recovery_keys.py`): public, PKCE, the return
address `http://127.0.0.1/callback`, the scopes `openid profile email
offline_access recovery_keys cloud_storage affiliate purchases verify`, and ours (`trusted`) - shown the consent page
every time all the same, being on the person's machine. The UltraAccount
application (`Apps/UltraAccount`) signs in with it in the browser and keeps
the session the other applications use.

**The service**, at the account's host (`<issuer>/v1`; with one host,
`<root>/v1`). JSON in, JSON out; an error is `{"error",
"error_description"}`; nothing is cached.

| | |
|---|---|
| `GET /v1/me/recovery-keys` | `Authorization: Bearer <access token>` with the scope `recovery_keys` → `{keys: [{id, app, label, created_at, released_at, releases}]}`. 401 `invalid_token`, 403 `insufficient_scope` |
| `POST /v1/me/recovery-keys` | `{app, label, secret}` - the half as 64 hex digits → 201, the key with its `id` (`e-` and 32 hex digits), which the application keeps. 400 `bad_request`, `bad_secret`; 409 `email_not_verified` (nothing could ever be released), `too_many` (20 for an account); 503 `not_configured` without the escrow key |
| `DELETE /v1/me/recovery-keys/<id>` | the key is gone; 404 `no_such_key` for another account's as for none |
| `GET /v1/recovery-keys/<id>` | for whoever holds the id, signed in or not: `{id, app, label, channels: [{channel: "email", to: "da***@example.org"}]}` |
| `POST /v1/recovery-keys/<id>/code` | `{channel: "email"}` → `{sent_to}`: a six-digit code to the account's address. 429 `code_sent` within a minute of the last, `too_many_codes` after five in a day for the account; 503 `mail_failed` |
| `POST /v1/recovery-keys/<id>/release` | `{code}` → `{secret}`. 400 `bad_code` - wrong, older than ten minutes, tried five times, or used |

**What holds it.**

- The half is stored sealed: AES-256-GCM under `ULTRASTORE_PORTAL_ESCROW_KEY`,
  bound to the key's id and the account, so a row copied to another account
  opens nothing. The escrow key is not in the database; a copy of the
  database alone releases nothing. Without the setting the service answers
  503 and keeps nothing. **Keep the escrow key in the backups and never
  change it**: the halves sealed with it are lost with it.
- The key's id is 128 random bits and is all a stranger needs to *ask* for
  a code - which then goes to the owner's mailbox, not to the stranger. The
  three calls without a token are counted per address (120, 30 and 60 an
  hour).
- A code is kept as a salted hash, lasts ten minutes
  (`RECOVERY_CODE_MINUTES`) and five tries; one a minute and five a day
  (`RECOVERY_CODES_PER_DAY`) go out for an account, whatever the key.
- The person is told by mail when a key is added and when one is released,
  and both are rows in the audit log (`recovery_key.add`, `.release`,
  `.remove`). A released key stays listed, with when and how often; the
  application that recovered removes it and leaves a new one.
- The profile page lists the keys with *Remove*; so does the UltraAccount
  application. Taking a service's access back does not remove its keys; a
  closed account's keys are not released, and an erased account's are
  erased (*Leaving an account*).
- `oidc cleanup` clears the codes that ran out.

## Leaving an account

Two ways to leave (0.8.0, `accounts/closure.py`), because they mean
different things, and one end:

| | What the person does | What happens | Coming back |
|---|---|---|---|
| **Closed** | *Close the account* on `/account/leave/`, with the password | Signed out everywhere, every service's access ended, nothing signs in to it. Kept whole for `ULTRASTORE_PORTAL_ACCOUNT_CLOSED_DAYS` (**365**) | Signing in with the right password in that time shows *This account is closed* with **Reactivate my account**; it is then as it was left, and the services need signing in again. A forgotten password can still be reset |
| **Deleting** | *Delete the account* on the same page, with the password | It stays usable for `ULTRASTORE_PORTAL_ACCOUNT_DELETION_GRACE_DAYS` (**90**); the account's page says the day it goes | **Keep my account** on the account's page takes the request back |
| **Erased** | nothing: the end of both, when the days are over | The row stays under its id with the address replaced (`erased-<id>@erased.invalid`, so the address is free again), the name and the password gone, every grant, token, sign-in and consent removed, everything it kept in the cloud storage deleted, its checks, proofs and papers at UltraVerify deleted, the memberships removed, and the audit rows it acted in naming `account <id>` in place of the address | None. The same person signing up again is somebody new |

A mail goes out when an account is closed and when a deletion is asked for,
with the day and the way back - which is also how the owner learns of it if
it was not their doing. A wrong password on a closed account says what it
always says: only the owner, with the password, is told it is closed.

**Who cannot leave this way:** an operator (another operator removes the
account) and the owner of a publisher (the publisher is handed over first:
an app must not be left with nobody behind it), and an account whose cloud
storage is renewed: its subscription is cancelled first, so that nobody pays
for what they cannot reach (*Cloud storage*). The page says which.

**What is not the account's:** orders and receipts. A purchase is reached by
its order's secret, not by the account, and stays as the law asks.

**The daily maintenance** erases what is due and is safe to run again:

```
ultrastore-portal accounts maintain    # part of the daily run (The timers)
ultrastore-portal accounts leaving     # who is closed or being deleted, by id, with the day
```

Without it nothing is ever erased: the accounts stay closed, or usable with
a date that has passed. The affiliate programme hangs a customer's binding
on these states (*Affiliates*): suspended while closed or deleting, restored
on the way back, gone with the erasure.

## Affiliates

UltraAffiliates, phases 1 to 3 of
[its design](../../Docs/Research/UltraAffiliatesDesignProposal.md) and the
first of phase 4 (`affiliates/`): **product links** (0.10.0), **the
customer's binding** (0.11.0), **the money** - the holdback and the
monthly payouts (0.12.0) - and the rest of it (0.15.0): the credit note
with the payout, Skrill paying it, a ban's settlement, the merchant's
report, the numbers and a risk score. A person the store knows advertises what the store sells; when
their link to a product brings its sale, they earn - and a new customer they
brought stays theirs, earning them the base on whatever that customer buys
later.

**Switched off unless switched on.** `ULTRASTORE_PORTAL_AFFILIATES=1`.
Without it none of its pages exists, `/r/...` is a 404, and no order earns
anyone anything.

**The rules, which the code holds to and the tests check:**

- **Free for the publisher, and every paid app is in it.** There is
  nothing to join, switch on or opt out of. Any active affiliate may take a
  link to any app.
- **A base and a boost.** The store pays an affiliate
  `AFFILIATE_BASE_PERCENT` (**5**) of the net price out of its own fee -
  the publisher's share is untouched. A publisher's **owner** may add a
  **boost of 1 to 45 %** of the net on an app, a category or everything
  (`/console/affiliates/`); the most specific one in force counts, and it
  comes out of the publisher's proceeds of that sale: the payment's
  `boost_amount`, which *Your share* and the payout leave out. A boost
  changed later does not change a sale already made.
- **The project's own products pay more** (0.30.0): `AFFILIATE_OWN_SOFTWARE_PERCENT`
  (**30**) on the software and `AFFILIATE_OWN_HARDWARE_PERCENT` (**10**) on
  the hardware - the marketplace's goods - that the publishers in
  `AFFILIATE_OWN_PUBLISHERS` (`ultra-os-project`) sell. It is the whole of
  what a sale earns, and it is earned **on every sale**: through a link to
  the product, by a bound customer, at a renewal. The 5 % still come out of
  the store's fee; the rest comes out of that publisher's proceeds, as a
  boost does, so nobody else pays for it. A boost the publisher set that
  comes to more counts instead. What else the project sells (books, music,
  a trade offer) earns the base.
- **Without VAT and without delivery** (0.30.0): a commission is reckoned on
  the price of the goods; what the parcel costs is not in it.
- **A basket is a sale for each of its lines** (0.30.0). The marketplace's
  checkout sends each line's link and the last one followed, as the buy
  page does, so two products reached through two affiliates' links earn
  each of them their own.
- **A link to a product wins that product** - `/r/<handle>/<app>/` - for
  `AFFILIATE_LINK_DAYS` (**90**): the last such link the order carries. The
  web buy page keeps the link's token in the session and sends it with the
  order; a client sends it as `ref` with `POST /v1/checkout`. `/r/<handle>/`
  leads to the shop: it wins no product, and it is what binds a new
  customer (below). `?s=<name>` tells an affiliate's campaigns apart.
- **A new customer is bound to the affiliate who brought them** (0.11.0).
  The last link a person followed, to a product or to the shop, is kept
  with the session and sent with an order (`via`). Somebody who has never
  paid for anything and followed one in the last `AFFILIATE_LINK_DAYS` is
  bound to its affiliate - at **sign-up**, or at their **first paid order**
  when they had the account already or the sign-up did not see the link.
  From then on **every purchase and every renewal of theirs earns that
  affiliate the base** - the 5 %, out of the store's fee - **and no
  boost**: a boost is for the link that sold the product (the project's own
  products pay their rate here too). One customer has
  one affiliate; one sale has one commission.
- **A product link by another affiliate wins that product, and moves
  nothing.** The other affiliate earns base and boost on that sale; the
  customer stays where they are bound, and the next purchase without a
  link is their affiliate's again.
- **Somebody who is buying cannot be claimed.** A link moves a binding in
  one case only, the **win-back**: a customer who paid for nothing - no
  order, no renewal - in `AFFILIATE_WINBACK_MONTHS` (**6**) and buys within
  `AFFILIATE_WINBACK_DAYS` (**14**) of following an affiliate's link is
  that affiliate's from this order on, whether they were another's or
  nobody's. "Paid" counts the account's orders and those under its address
  from before orders knew accounts.
- **The binding follows the customer's account** (*Leaving an account*):
  suspended while the account is closed or its deletion is asked for -
  nothing is earned on it then, and nobody new is bound to an account on
  its way out - in force again, to the same affiliate, when the person
  comes back, and removed with the erasure. What it earned stays, with no
  customer behind it. A renewal follows the customer: it earns whoever
  they are bound to on its day.
- **It ends with the affiliate's ban or erasure**; a block or a pause
  leaves the customers theirs and earns nothing meanwhile. Nobody is their
  own customer, and a purchase from a publisher the affiliate belongs to
  earns nothing.
- **A guest's purchase binds nobody**: a binding is between two accounts.
  It counts once the order is the account's (*Buying*).
- **Who does not earn:** the buyer themselves (the order's address is the
  affiliate's), a member of the publisher selling the app, and an affiliate
  who is not active.
- **Only a person following a link counts.** A page fetched as a picture, a
  script or a frame (`Sec-Fetch-Dest`) records no click.
- **Every link has its QR code, as a picture beside it** (0.12.0):
  `/r/<handle>/qr.svg` and `qr.png`, `/r/<handle>/<app>/qr.svg` and
  `qr.png`, `/affiliate/join/<handle>/qr.svg` and `qr.png`. `?s=<campaign>`
  is carried into the link the code holds; `size` is a PNG's width in
  pixels (about 120 to 2000), `level` the error correction (`L`, `M`, `Q`,
  `H`; `Q` unless said, which survives a quarter of the code being
  damaged), `download=1` makes it a file to save. A picture asked for is
  no link followed: nothing is counted. It exists for an active affiliate
  and a public app, and is a 404 otherwise. **One address, whoever asks** -
  a web page, a poster's designer, the native store. The portal draws the
  code itself (`qr.py`, a port of the generator the framework bundles for
  its own QR plugin; the PNG is written with Pillow), so the three
  dependencies stay three; it was compared module for module with a second
  generator and read back by a decoder when it was written.
- **A campaign's name** in a link (`?s=`) is letters, digits, dots, dashes
  and underscores, 32 at most; anything else becomes a dash.
- **The superaffiliate.** Whoever's recruiting link
  (`/affiliate/join/<handle>/`) brought an affiliate in - or, before any
  such link, **whoever the new affiliate is bound to as a customer** -
  earns
  `AFFILIATE_SUPER_PERCENT` (**10**) of each of that affiliate's
  commissions, **on top** and at the store's cost - the affiliate's is not
  reduced, and the publisher pays none of it. One level up and no further.
  The operator may set another share, or none, for one affiliate.
- **Pending, then approved** after `AFFILIATE_APPROVAL_DAYS` (**30**).
  **Of hardware - the marketplace's goods, whoever sells them - the days
  count from the delivery** (0.30.0, *When goods are there*, under *Payouts*
  in *Buying*) and nothing is paid before the seller marked the parcel sent;
  the commission is *waiting for delivery* until then. A
  refund or a chargeback takes the commission back in the proportion of the
  money, as a line below zero - the affiliate's, the superaffiliate's and
  the publisher's boost alike - so a sale refunded in parts nets to nothing
  for everybody. Given back after a payout, it leaves the affiliate owing,
  and the next sale makes it up.
- **Five percent are held back for six months** (0.12.0). When a commission
  is approved, `AFFILIATE_HOLDBACK_PERCENT` (**5**) of what is left of it -
  what a refund took in the meantime is off it - goes into the **holdback**,
  until `AFFILIATE_HOLDBACK_MONTHS` (**6**) after the sale was paid; the
  rest is in the balance. Of a commission of 10.00, 9.50 are in the balance
  after 30 days and 0.50 follow six months after the sale. What is given
  back in that time **comes out of the holdback first**, then off the
  balance. On its day what is left is released into the balance. The
  superaffiliate's share is held like the commission it is a share of. The
  affiliate's page shows the amount held per currency and the next release
  with its day, beside pending, balance and paid, and what is held of each
  line.
- **Paid monthly, per currency, from 25.00** (`AFFILIATE_PAYOUT_MINIMUM`).
  A payout takes what is due on its day: the approved commissions less
  their holdback, what was given back, and the holdbacks released. A
  balance under the minimum makes no payout and is **carried** to the next
  month. An affiliate whose **account is closed or being deleted is paid
  whatever is owed**, and the holdback as it is released. A line is in one
  payout and no more; a payout is the affiliate's **statement**, line by
  line - a statement, not a tax document.
- **The credit note comes with the payout** (0.15.0). An affiliate renders
  the store a service and writes no invoice, so the store writes the
  document itself: a **self-billed credit note**, numbered in the same
  series as the store's invoices (`INVOICE_PREFIX`, no gap), issued when
  the payout is made and shown on it (`/affiliate/payouts/<no>/document/`,
  a page to print or save as PDF). The payout's amount is the remuneration
  before VAT: an affiliate who gave a VAT id of the seller's country has
  VAT at that country's rate **added on top**, and the operator transfers
  the gross; a VAT id of another EU country gets the reverse-charge note;
  no VAT id, no VAT shown, and the note says so. Nothing is issued while
  the seller's tax details are not configured. The tax adviser's answer
  to the design's question T1 may change a note; the mechanics stay.
- **Skrill pays it** (0.15.0) where the affiliate gave a **Skrill
  address** in their profile and the store's Skrill API is configured
  (`SKRILL_PAY_TO_EMAIL`, `SKRILL_API_PASSWORD`; whichever provider the store
  sells through, and without them nobody is asked for an address): *Pay through Skrill* on
  the payout's page sends the gross from the store's Skrill account
  (the Automated Payments Interface's send money, `billing/providers/skrill.py`)
  and marks the payout paid with Skrill's transaction id. Skrill is given
  the payout's number as the transfer's reference, so a second try pays
  nothing twice. Everything else is still paid at the bank and marked paid
  by hand.
- **A ban is settled on the record** (0.15.0): *Settle the ban* on the
  affiliate's page forfeits every pending commission and what is still
  held back, and either pays what was approved and owed in a last payout
  whatever the minimum, or forfeits that too when the operator says so;
  what it did is written into the ban's record, in words. Done once per
  ban. A block still holds the money until it is lifted.
- **A merchant reports an affiliate** (0.15.0): a form on
  `/console/affiliates/` - what the affiliate did with the merchant's
  products, where and when - goes to the operator, who looks, decides on
  the affiliate's page, and closes the report with what was found; the
  merchant reads it. A merchant cannot decline a commission; this is the
  way instead.
- **The affiliate's numbers** (0.15.0): on `/affiliate/`, for 7, 30, 90 or
  365 days, the clicks, sales, new customers and earnings; the earnings by
  week over the last twelve, by source; the campaigns (`?s=`) with clicks,
  sales, rate and earnings; what sold. Clicks older than the days a link
  counts live on as counts per day, so a year's figures are whole.
- **A risk score** (0.15.0), the first of the design's phase 4: the daily
  maintenance gives every affiliate points for patterns in the clicks and
  sales - a flood of clicks that sells nothing, a burst on one day, sales
  mostly given back, customers signed up at one address domain in a day,
  several sales to one payer - with the finding behind each, for the
  operator's eye (`stats.py`). Three points mark the affiliate on
  `/operator/affiliates/` (*Flagged*). A score decides nothing.
- **A code's colour and caption** (0.15.0): `color` (one of eight dark
  colours; a light one would not scan) and `caption` (a line of text under
  the code, 48 characters) on the picture's address, and in the link maker.
- **The statement as a file** (0.15.0): `/affiliate/payouts/<no>/csv/`,
  one row per line of it, for a spreadsheet; the operator's payout page
  has the same (`?format=csv`).
- **The native store's links** (0.15.0): `ultrastore://r/<handle>[/<app>]
  [?s=<campaign>]`, which the store registers beside its `code` links. The
  store reports the click (`POST /v1/affiliates/click`), keeps the token
  for the days a link counts, and sends it with the checkout as `ref` (the
  link to the app) and `via` (the last link followed), exactly as the web
  buy page does - so a purchase in the app earns the affiliate, and a new
  customer who signs in later is bound by it.
- **Identified, not anonymous.** A profile is active once its phone number
  is proven - a six-digit code by text, good for ten minutes and five
  tries - and somebody has looked at their identity document. One person has
  one profile, and an affiliate is eighteen or older. **Who looks:**
  - With UltraVerify on, a verifier in a video call (*UltraVerify*). The
    programme learns whether they were met and are of age, whether the payouts
    go to the name that was checked, and a keyed hash by which it finds a
    second profile of the same person - **not the name and not the birthday**.
    What it had written down itself goes over there and is deleted here. An
    affiliate who was there before is asked by mail to be met within
    `VERIFY_PUBLISHER_MONTHS`, and once more a month before the end; **nothing
    of theirs stops for it**, and the operator's list says who was not met.
  - Without it, the operator, who writes down what the document says: the name,
    the date of birth, the document and its country. **No picture of a document
    is kept.**
- **Blocked or banned.** A blocked affiliate's links count nothing and what
  they earned is held - nothing is approved, released or paid, a payout
  made before the block included - until a day or until lifted; a banned one's
  relations to other affiliates end, for good. Each has a **record** that
  is added to and never edited: the rule, what happened, the evidence, the
  money, and what the affiliate said to it. The affiliate sees the rule and
  what happened at once, can put a statement on the record, and is given
  the whole of it on request.
- **Nobody sees who bought.** An affiliate sees the product, the day and
  the commission, and of a bound customer a number ("your customer no. 12")
  and how many there are; a publisher sees which affiliate sold how often
  and what its boosts cost. The customer sees who referred them, on
  `/account/`.
- **The profile follows the account** (*Leaving an account*): closed with
  it, back with it, emptied when it is erased - the row stays, so what it
  earned and a ban's record still name something.

**The pages.** `/affiliate/` - apply, prove the phone number, then the
numbers for a period, the links, what was earned, held back and paid, the
payouts, the affiliates brought in; `/affiliate/links/` - the link maker:
where a link leads (the shop, a product, the application to become an
affiliate), the campaign it belongs to, the code's colour and caption give
the link, to copy, and its QR code, to save as SVG or PNG;
`/affiliate/payouts/<no>/` - a payout's statement, `.../csv/` the same as a
file, `.../document/` its credit note; `/affiliate/products/` - every paid
app and every paid product of the shops with what a link to it pays. `/console/affiliates/` - what a link to
each of the publisher's apps earns today, the boosts, what affiliates sold,
a report of an affiliate and its outcome. `/operator/affiliates/` - the
reports from merchants, the applications, the review, block and ban with
their record and the ban's settlement, an affiliate's share, money and
risk score; `/operator/affiliates/payouts/` - the payouts, to make and to
pay, through Skrill where the affiliate gave an address.

**The portal moves no money.** *Make the payouts* on
`/operator/affiliates/payouts/` (or `ultrastore-portal affiliates payouts
[--until YYYY-MM-DD]`, by default for the last day of last month) writes
them; each says what to pay and where - the affiliate's payout details as
they stood. The operator pays it at the bank or the provider and marks it
paid with the transfer's reference, which is refused empty. An affiliate's
own page makes that one affiliate's payout for what is due today, for the
one who is leaving.

**When the affiliate changes where the money goes** - the payout details or
the Skrill address, from the page or the application - they are mailed and
their payouts wait, as a publisher's do (*When the place the money goes to
changes*, under the payouts to publishers). It counts for the affiliate who
is leaving and for the last payout of a ban as well; what the affiliate gave
when applying does not wait. The affiliate's page and the application say
until when.

**A text message** goes through [BudgetSMS](https://www.budgetsms.net)
(0.29.0; before, through a gateway of the operator's own, `TEXT_GATEWAY_URL`,
which is not read any more): one GET with the account - `BUDGETSMS_USERNAME`,
`BUDGETSMS_USERID` and `BUDGETSMS_HANDLE`, as its control panel shows them -
and the sender, `BUDGETSMS_FROM`. Without the account the store cannot send
one: the affiliate's page says so, and the operator confirms the number at
the review. **Every text is the operator's money**, and a store that texts
on request is paid for by its operator to whoever asks often enough ("SMS
pumping": the number belongs to whoever asks, and its carrier shares what the
text cost). So the texts that went out are written down (`TextSent`: the
profile, the number as a keyed digest, when; a month long) and counted in the
database, the same for every worker and every address: three in a day to one
number whichever profile asks (`AFFILIATE_TEXTS_PER_NUMBER_PER_DAY`), ten in
thirty days for one profile (`AFFILIATE_TEXTS_PER_MONTH`), and 100 in 24 hours
all together (`TEXTS_PER_DAY`, the bill's upper bound; 0 sends none). Past
the last the store sends none, writes `affiliate.texts_paused` into the audit
log and mails `TEXTS_ALERT_EMAIL`, once a day. A text the gateway did not take
is not counted. BudgetSMS answers `OK <id>` or `ERR <code>`; the log has either,
the id because BudgetSMS asks for it when a text did not arrive. `ERR 1002`
is a wrong username, userid or handle, `ERR 1004` a server whose IP address
the account does not allow (add it to the account), `ERR 1001` an account
without enough credit. Try the account from the server first: `testsms`
answers as `sendsms` does, but sends nothing and costs nothing:

```bash
curl -G "https://api.budgetsms.net/testsms/" \
  --data-urlencode "username=USERNAME" --data-urlencode "userid=USERID" \
  --data-urlencode "handle=HANDLE" --data-urlencode "from=UltraStore" \
  --data-urlencode "to=49612345678" --data-urlencode "msg=Hello from UltraStore"
```

**Daily**, `ultrastore-portal affiliates maintain` lifts blocks
whose time is over, approves what is due and sets its holdback aside,
releases the holdbacks whose day has come, counts clicks older than the
link's days by day before removing them, makes up the payouts that waited
for new payout details, and writes every affiliate's risk score.
**Monthly**, `affiliates payouts`. Both are in what the two timers start
(*The timers*). Without the first nothing is ever approved or released; without the second
nothing is ever to pay. `affiliates owed` and `affiliates cost` say what no
payout has taken and what is held back, and what the programme cost the
store's fee and the publishers' boosts.

**Moving from 0.11.0.** A payout written down before was paid when it was
written: each is marked paid, up to its day. Commissions approved before
have no holdback; those approved from now on do.

**The application** (0.30.0). [UltraAffiliates](../../Docs/UltraAffiliates/README.md)
(`Apps/UltraAffiliates`) does what `/affiliate/` does, in a window on the
person's machine, signed in with the session every ULTRA OS application
shares: the desktop's client may ask for the scope `affiliate`
(`identity/migrations/0004_affiliate_scope.py`). Its service is
`api/affiliates.py`, on the same functions as the pages:

| | |
|---|---|
| `GET /v1/affiliates/programme` | anyone: what is earned (`base_percent`, `own_software_percent`, `own_hardware_percent` - empty where there is no such rate -, `super_percent`), the days, the holdback, the minimum, the terms, the colours of a code |
| `GET`, `POST`, `PUT /v1/affiliates/me` | the person's profile with its sums, or `null`; applying; changing the details - a change of `payout_details` or `skrill_email` is mailed to the person, and the profile's `payouts_from` is the day payouts are made again. `identity_url` is where UltraVerify checks who they are, empty when it has or is off; `identity_by` the day until when one who was there before is asked to |
| `POST /v1/affiliates/me/phone`, `.../phone/confirm` | a code by text, and `{code}`; 429 `too_many_requests` when the number's, the profile's or the day's texts are used up |
| `POST /v1/affiliates/me/pause`, `.../resume`, `.../sanctions/<id>/statement` | a pause, its end, `{statement}` to a block or a ban |
| `GET /v1/affiliates/me/numbers?days=`, `.../commissions?offset=&limit=`, `.../products?q=` | the numbers of a period, the commissions, what can be advertised with the person's link |
| `GET /v1/affiliates/me/payouts`, `.../payouts/<id>`, `.../payouts/<id>/csv` | the payouts, a statement, the same as a file |

`Authorization: Bearer <access token>` for everything under `me`: 401
without a good one, 403 `insufficient_scope` for a sign-in from before the
scope was asked for (the person signs in once more), 404 while the
programme is switched off. An amount is a string with two decimals and
stands beside its currency; `invalid` (400) names each wrong field under
`fields`.

**What the binding does not reach yet.** The native store sends a link's
token with the checkout since 0.15.0, so a purchase made in the app earns
the affiliate; an order made in the app signed out is nobody's and binds
nobody until its owner opens it signed in under the same address, or adds
it to the account (*A person's purchases*). With the account on a host
of its own (`ACCOUNT_HOST`), a sign-up there does not see the link the
store's session holds; the binding is then made at the first order.

**Not built** (what is left of the design's phases 3 and 4): fixed boosts
for hardware and an approval counted from delivery (it counts from the
payment for goods too); affiliate codes; sales
made outside the portal (the conversions call for UltraPress shops).

## The shops

Beside the app store the portal runs the shops of the design's variants
(`Docs/UltraStore/design/README.md`): the **marketplace** (`/market/`,
goods with delivery and returns), **B2B trade** (`/trade/`, offers priced
by quantity with quote requests), **video** (`/video/`), **music and
podcasts** (`/music/`) and **books and audiobooks** (`/books/`). The code
is `shops/` (the models and the services), `web/shops.py` (the public
pages and the basket), `web/shops_console.py` (the merchant's side) and
`templates/shops/`.

- **A product is an App row of a product kind** - `goods`, `offer`,
  `video`, `album`, `podcast`, `ebook`, `audiobook` - with a `Product`
  beside it for what the shop needs beyond an app (the department or
  genre, the creator, a deal's regular price, stock and delivery, the
  tiers, the file and the sample, the tracks). So the money is one thing
  for every shop: an order, its payment with the store's fee and the
  publisher's share, the tax invoice, the payout, the affiliate's
  commission and the advertisement a sale followed are exactly the app
  store's. The catalog the native store reads carries software only
  (`App.objects.public().software()`); the app pages and `/v1/apps` list
  software only; a product's page is in its shop.
- **Looked at once, then the merchant's** (decided 2026-12-27; until
  0.27.0 nobody looked). A product has what it needs (a summary, a
  description, a cover, its department or genre, a price or free, the
  file or the tracks, stock above zero) and its merchant presses *Send to
  the store*: it then waits on the review queue (`/operator/products/<id>/`,
  for whoever holds `review.decide`), where the operator sees what a buyer
  would see and releases it or asks for a change with a reason, which is
  mailed. A decision names the version that was on the operator's page:
  changed since, it is not decided. Released, it is its merchant's: edits,
  *Take down* and *Publish* again need no second look, and the operator
  suspends a product as an app. *Take down* leaves its buyers what they
  bought. **The switch** *Look at new products first* on the review queue
  turns the look off (`shops.review`); what waited then goes live when its
  merchant publishes it. What was in a shop before 0.27.0 counts as
  released.
- **The basket** is kept in the session by a key; its lines group by
  seller, each seller's delivery is the dearest line's delivery price,
  waived from the lowest free-delivery threshold among the lines. A trade
  offer's line takes the tier its quantity reaches, never less than the
  minimum order; goods never more than the stock.
- **One payment for every seller.** The checkout writes one order per line
  (`Order.quantity`, `Order.delivery_charge` on the seller's first line,
  `Order.checkout`) and one `Checkout` with the total, the mail and the
  delivery address; the provider's transaction names the checkout, and its
  report settles every order of it (`process_checkout_status`), each with
  its own payment, receipt, invoice and share. A refund of such an order is
  always for its own amount, never the transaction's whole. On a paid
  goods order a `Delivery` is made from the address; the merchant marks it
  sent (carrier, tracking number, tracking link) and delivered; the buyer
  asks for a return within the product's window from the order page, and
  *Goods back* refunds the order in full. Goods bought without the basket
  have a `Delivery` too, without an address: the merchant asks the buyer.
- **The buyer is told** (0.30.0, `shops/progress.py`) of every step: sent,
  delivered, back and refunded - and when a tracking link comes later or
  changes. A mail goes to the address of the order at each
  (`templates/mail/parcel.txt`), with the carrier's page to follow the
  parcel on, the order's page and the merchant's address. The UltraStore
  application shows the same to whoever is signed in (`GET /v1/parcels`,
  `api/parcels.py`): what the account bought, and what was bought signed out
  with the account's address. A mail that cannot go out does not undo the
  step, and the buyer's own steps are not news to them. The **tracking link**
  is an https address with a named host and no sign-in in it, or it is
  refused; the order's page and the application say where it leads before it
  is followed, because it is the merchant's word and not the store's. It can
  be added, changed and taken off while the parcel is on its way.
- **The seller is told** (0.30.0, `shops/selling.py`) of what was bought, as
  soon as it is paid: one mail for a basket's goods of one seller, to the
  publisher's support address and the members who can mark a parcel, the
  owner and the developers (`templates/mail/sold.txt`). The buyer's address
  is not in it: it stands on `/console/deliveries/`, which also says when the
  money went back and nothing is to be sent any more. **A parcel that is not
  marked sent** `ULTRASTORE_PORTAL_SHIP_REMINDER_DAYS` (3; 0: no reminder)
  after it was paid brings a reminder, then one a week until it is - one mail
  that names all of a seller's late parcels (`templates/mail/unsent.txt`),
  from the daily maintenance (*The timers*). A product that promises a longer
  delivery is late only when that time is over. Left out are orders whose
  money went back and shares already paid out. Ebooks, music, films and trade
  offers have no parcel and bring no mail.
- **Reviews come from paid orders and nowhere else**: one per order, for
  goods once delivered; the merchant replies in public; the product's
  average and count are kept on it. A review says whether the buyer read,
  listened or watched to the end.
- **What a buyer gets**: the bought file or the tracks from the order page
  (and the `play` addresses on the product's page while the order is in
  the session or on the account), the sample before buying, a video that
  plays in the page, an album's sample, a book's sample chapter. Files are
  served from the media folder under unguessable names; they are not
  DRM'd and not watermarked.
- **A quote request** on a trade offer goes to the supplier's console; the
  answer is mailed to the asker and kept on the request. Trade holds no
  escrow: an order is paid like every other purchase, with the supplier's
  invoice.
- **Advertising in the shops** (0.14.0): a merchant promotes a product as
  a publisher promotes an app - *Promote* on the product's console page,
  the same campaign, budget, words, bids, balance and report - and **an
  advertisement stays in the shop its listing is sold in** (decided
  2026-12-01): the Promote page lists that shop's places and no other, a
  campaign with a place elsewhere is refused, and the choosing code skips
  a listing from another shop whatever was ticked. In a shop the category
  is its department, topic or genre, and a search looks through the
  creator too. Each shop's pages ask by the placements of
  `shops/constants.py` (`market-home`, `market-search`,
  `market-department`, `market-product` and their counterparts; seeded
  not open in `promote/migrations/0002` and `0004`); the operator opens
  them on `/operator/promote/`, one by one or a shop's together. An order from the basket counts back to the click
  on its product's advertisement as an app's order does.
- **The merchant's console**: *Products in the shops* lists them by shop;
  *List a product* names the kind and the id; the product's page edits the
  listing and the kind's facts, the cover and the pictures, the tracks of
  an album or the episodes of a podcast, publishes and takes down; the
  deliveries, the quote requests and the reviews have pages of their own.

Not built: other sellers' offers of one item, questions and answers,
vouchers, a deal's countdown; renditions, live streams, comments beyond
reviews, channel subscriptions; streaming by subscription, playlists and
the now-playing bar; the reading place kept across machines and the credit
subscription; company buyer accounts, quotations as orders, escrow (a
licensing question, see the design README); the native store showing the
shops.

## Advertising

UltraAds, phase 1 of
[its design](../../Docs/Research/UltraAdsDesignProposal.md) - **sponsored
listings in the app store** - and the first half of phase 2, **the
console** around them (*The console*, below). A publisher promotes one of
its apps - or, since 0.14.0, a merchant one of its products in the shops
(*The shops*); the listing's own card then appears, marked *Sponsored*,
where the page calls for it, in the shop the listing is sold in and in no
other; the publisher pays when someone clicks. Since 0.26.0 somebody who
lists nothing here advertises too, with **a direct ad** (*Direct ads*,
below), and every shop's pages say how to publish there and how to
advertise (*The two invitations*).

**Switched off unless switched on.** `ULTRASTORE_PORTAL_PROMOTE=1` turns
advertising on. Without it there is no *Promote* button, none of its pages
exists, the JSON service answers an empty list, and no page shows an
advertisement. `ULTRASTORE_PORTAL_PROMOTE_TOPUPS=1` is a second switch for
paying money into a balance - **leave it off until the store writes tax
invoices** (*What comes next*, 2); until then a balance comes from the
operator's vouchers.

**The rules, which the code holds to and the tests check:**

- **Chosen from the page, never from the person** (decided 2026-11-24).
  The search words, the category, the app being looked at, the system: that
  is all `promote/decide.py` is ever handed. It takes no request, no session
  and no account, so it could not use one. There is no profile and no
  history, and the *Why this ad?* page says so with what matched.
- **Always marked.** Every advertisement carries *Sponsored*, dark on
  light, above the card, with *Why this ad?* beside it: who paid, what it
  matched, and *Report this advertisement*.
- **Money moves no unpaid result.** The store's search and its order are
  made first (`store/queries.py`) and left as they are; advertisements are
  placed before them. Editor's picks, *New and updated* and the rest are
  never sold.
- **Relevant or not shown.** In a search an advertisement must answer the
  search by the store's own rule; in a category be of the category; beside
  an app be of its category. Below that it is not shown at any price. A
  short list does not repeat above itself an app it already shows.
- **An auction on top of a price list.** Rank is the offer times how often
  the listing is clicked in that place. The winner pays what it took to stay
  ahead of the next publisher's - never more than it offered, never less
  than the placement's floor, which the operator sets. With one advertiser
  that is the floor. A publisher's own campaigns never bid against each
  other.
- **Prepaid, charged once.** A click draws the balance down; at zero the
  campaigns wait and the publisher was mailed before. A click is charged
  once however often it is told. Not charged: the publisher's own click, a
  burst from one address, a click on a campaign that ended meanwhile, and
  what the operator credits back.
- **Counted, not followed.** Shown, clicked, spent, installed and ordered
  are numbers per campaign, place, country and day. A click row holds no
  account and no address and is removed after a month
  (`ultrastore-portal promote cleanup`, in the daily run). An order counts for
  a campaign only through the token the buyer's own store kept from the
  click and sent with the checkout (`POST /v1/checkout`, `promote`); a
  publisher reads "3 orders, 59.70 EUR", never who.

**The publisher's pages.** *Promote* on an app's console page
(`/console/apps/<id>/promote/`, and on a product's) is the shop's door:
**where** - the places of the shop the listing is sold in (search, lists,
the front page, beside similar listings), the open ones ticked, one that
is not open yet listed as such; no other shop's, since an advertisement
stays in its own shop (decided 2026-12-01, which narrows the 2026-11-24
list of every shop) -
**how much** a day and, if wanted, the most for a click, and **how long**.
`/promote/` lists the campaigns with what each cost and brought;
`/promote/campaigns/<n>/` is one campaign's report by place, day and
country, with *Change*, *Pause* and *End*; `/promote/balance/` the balance,
what went in and what was spent by day. A publisher new to advertising has
a ceiling per day for its first weeks.

**The console** (0.6.0) is what a campaign's own page adds to the three
fields of *Promote*:

- **Search words.** Without any, a campaign is shown for every search its
  listing answers. With its own - each matching *every word in any order*,
  *the words together in this order*, or *exactly this search* - it is shown
  for the searches that match one of them, and no others. **The relevance
  floor still holds**: the listing itself must hold half of what was
  searched (a setting), so a photo editor that bids on "spreadsheet" is not
  shown for it at any price. A word marked *never for this* keeps the
  campaign out of every search it matches.
- **What people searched** when it was shown, with how often and the click
  rate. A search is named only once it was shown often enough to be many
  people's (the same threshold a country has in a report); a rare one could
  be one person's and is counted under *other searches*. The rows are kept
  a month, like the click rows.
- **An offer per place**: the most to pay for a click in the search, in a
  category list, on the front page, beside similar apps - each its own
  figure, or empty for the campaign's.
- **What the numbers suggest**: the budget ran out on several days; it is
  seen and seldom clicked; people click and do not install; the balance
  covers less than three days; its own words were never searched. A
  sentence each; nothing is changed for the publisher.
- **The report as a file** (CSV: by day, by place, what was searched). A
  search is whatever someone typed: one that a spreadsheet would run as a
  formula is written as plain text.
- **Who may do what.** Of a publisher's people an *Owner* does everything;
  **Marketing** runs the campaigns; **Billing** pays into the balance;
  **Analyst** reads, the file included, and changes nothing; a *Developer*
  reads advertising and keeps the apps. Marketing, Billing and Analyst do
  not reach the apps, their listings or releases. (There is still no page
  to invite a person: a membership with a role is made in the admin site.)
- **The advertising policy.** A document with versions, written by the
  operator at `/operator/promote/policy/` and shown at `/promote/policy/`.
  Once one is in force a publisher accepts it where it starts or changes a
  campaign, and a new version makes every campaign wait until its publisher
  accepts that one. **A text is prepared** (`promote/policy_text.py`: what
  an ad must be, what is not advertised, the page behind it, who looks, how
  ads are chosen, what is charged, what happens to one that breaks it) and
  stands in the form until the first version is in force. **It is not in
  force by itself**: what the store refuses to advertise is the owner's to
  decide, and no lawyer has read the text. While none is in force, the
  review queue and the Advertising page say so. The text says what the code
  does, so a change to one is a change to the other; it does not say
  whether an unused balance is paid back, which is not decided.
- **A product's advertisement waits for the operator** (0.27.0,
  `promote/listing_ads.py`). An app's was reviewed with its releases; a
  product is its merchant's to change at any time, so its card is looked at
  under *Ads to confirm*, beside the direct ads, before it is first shown.
  **What was confirmed is what is shown**: a new name, summary, cover or
  maker waits again, and the ad is not shown meanwhile. The price, the
  budget, the days and the places change without another look. The campaigns
  for products made before 0.27.0 wait as well.
- **The library** (`/promote/library/`, `GET /v1/promote/library`, linked
  from every page's foot): every advertisement that runs or ran in the last
  twelve months, for anyone - what is promoted, who pays, from when to when,
  where, and for which searches. What a campaign excludes is its own
  business and is not listed.
- **Hide this ad** on every advertisement: remembered in the browser
  (`localStorage`) and nowhere else. The store is not told, so it cannot
  know who hid what; the page leaves the card out.

### Direct ads

An advertisement that promotes no listing (0.26.0, `promote/direct.py`):
the advertiser's own picture (1200 x 440), headline (50 characters), a
line of text (80) and an address, which may be a website outside the
store. **The advertiser needs no shop**: whoever has an account gives a
name and a mail address with the first ad and is an *advertiser*
(`Publisher.advertiser_only`) - in good standing for advertising and
nothing else. None of a publisher's pages opens to it, no page of the
store shows it, and the catalog does not name it. Becoming a publisher
later is the application every publisher makes, with the same account,
balance and ads.

- **Somebody looks first.** An app's listing was looked at when it came into
  the store; a direct ad was not, so it waits. *Ads to confirm*
  (`/operator/promote/ads/`, for whoever holds `programmes.manage`; the
  number waiting is in the operator's menu and on the review queue) shows
  its card, who sends it, where it leads, the shops, the days, the budget,
  and what the portal could tell: whose website it is, a price in the
  headline, the picture's shape, the policy, the advertiser's earlier ads.
  The operator confirms it, asks for a change or refuses it - the last two
  with a reason, which is mailed.
- **Then it runs by itself**: from its first day until its last, while
  there is a balance.
- **What was confirmed is what is shown.** A new picture, headline, text or
  address, or one more shop, waits for the operator again, and the ad is
  not shown meanwhile; the budget, the days and fewer shops change at once.
  A decision names the version that was on the operator's page: changed
  since, it is not decided. A link on a page somebody still has open leads
  nowhere, and is not charged, once the ad waits, is stopped or refused.
- **Where**: the Sponsored row of a front page and the top of a list, in
  every shop it is ticked for, in all of a shop's lists or in chosen ones.
  **Never among a search's results and never beside a listing**: there an
  advertisement has to answer what the page is about, and this one has no
  listing to answer with. One of an advertiser's to a page.
- **What it may not be**: a price or a rating in the headline (the page it
  leads to changes, the headline does not), an address that is not https,
  names a number or a port, or hides its host behind an `@`. The card
  always names the website. **The portal never opens the address itself**:
  whether a page is what it says is a person's to judge, and a server that
  fetches what a stranger typed fetches from inside its own network. So
  the portal does not notice a page that changes after it was confirmed:
  a report or a look does, and *Stop* takes the ad off at once.
- **Clicks** are charged as every other. Nothing is handed to the website
  about who clicked, and no order is counted back.
- **An advertiser's account closes** once its ads have ended (a
  publisher's owner hands the publisher over first, as before); erased,
  its row keeps the receipts and loses the name, the address and the
  website.

### The two invitations

Two offers, kept apart on every page (`web/take_part.py`):

- **Publish or sell here** - dashed, in the shop's colour, in the words of
  what that shop takes in: *Publish your app*, *Sell your products*,
  *Release your music* and so on. The last card of the front page's newest
  row and of a list of up to two pages, and a panel at the foot of every
  front page. Not among a search's results. It is the store's own, so it
  is there with advertising switched off too.
- **Advertise with UltraAds** - solid and neutral, the same in every shop,
  for somebody who need not sell anything here: *Your ad here* where a
  place in a front page's Sponsored row is not taken, a strip under a list
  (*Be seen in Home and kitchen*) with the least a click costs, and a panel
  beside the other one. Only with advertising switched on, and the card
  and the strip only where the operator opened the place.

The design is
[`UltraAdsDesignProposal.md`](../../Docs/Research/UltraAdsDesignProposal.md)
§4.3's third kind, with the owner's decisions of 2026-12-27.

**The operator's page** (`/operator/promote/`): the placements by shop,
with how many advertisements each holds, the least a click costs there and
open or switched off - a shop that was never open is opened there, all its
places together or one by one; a place no page shows yet (`games-search`,
`trade-suppliers`) is not; every campaign with *Stop* (the reason is the publisher's to
read) and *Let it run*; a voucher into a publisher's balance; the recent
clicks with *Did not count - credit*; revenue by place and by day; the
advertising policy in force and the page that writes the next; and the settings
(one advertisement per so many results, the days an order counts back, the
burst rule, the ceiling for a new publisher, the threshold under which a
country is folded into "other" in a report). Every action is a row in the
audit log. **The floors in the table are starting values, not decided
prices.**

**For a store's client that draws its own pages** (the native store, since
0.27.0; the web store does not use it yet). The catalog names it as
`promote_url` while advertising is switched on:

| | |
|---|---|
| `POST /v1/promote/decide` | `{placement, count?, results?, context: {q, category, listing, os, country}, seen: [campaign ids], skip: [app ids]}` → `{ads: [{token, kind, id, name, campaign, label, payer: {id, name}, why: [...], why_url}]}`. With `"direct": true` a direct ad may be among them: `kind` is `direct`, its card is in `card` - `{headline, text, domain, picture: {url, width, height}, open_url}` - and a click opens `open_url`, which counts it; without it a client that cannot draw one never gets one. Asked **without saying who asks**: a request with an `Authorization` header is refused, and nothing reads a session. `seen` is how a device keeps one advertisement from being shown forty times, without the server learning who saw what; `skip` names the apps a short list on the page shows already, which are not advertised above it |
| `POST /v1/promote/events` | `{events: [{token, type: shown \| clicked \| installed}]}` → `{accepted}` |
| `GET /v1/promote/why/<token>` | who paid, and what it matched |
| `POST /v1/checkout` | takes `promote`, the token of the advertisement last clicked, beside `code` |

Placements: `store-search`, `store-category`, `store-home`, `store-detail`
for the app store, `games-home` and `games-genre` for the games shop, the
other shops' in `shops/constants.py`.
The pages the portal draws itself ask the same function in the same request.

**Not built yet.** The web store showing advertisements. Of the console: several listings in one campaign (ad groups), banners
in other shapes than a card, fixed slots booked from a
calendar, invoices (they wait for the store's tax invoices), a monthly
summary by mail, how full each placement is. An order refunded later is not taken out of a report;
the page a browser is on is not kept from showing the same advertisement
often (only a client that sends `seen` is).

## Feedback

**UltraFeedback** - what the people using ULTRA OS tell the project: the
**error reports**, the **feature wishes**, the **proposals** for more apps
and services, and the **inquiries about programming work**, about any
ULTRA OS app, the framework or one of its libraries. The
[UltraFeedback](../../Docs/UltraFeedback/README.md) app is its window for a
person, [UltraAdminSupport](../../Docs/UltraAdminSupport/README.md) the
team's; both speak to the JSON service under **`<root>/feedback/`**
(`api/feedback.py`, which lists every call; `feedback/` holds the records
and the rules). It keeps:

- the **products** an item can be about: every app, the framework and each
  library, from `ultrastore_portal/feedback/products.json` (the app is built
  with the same file as its offline copy). A product the list gains is
  added with the next `migrate` - so with the next start - and one the team
  changed is left as it is. An internal tool - the demo, the test
  harnesses, the staff consoles - is flagged and offered to nobody outside
  the team; the form's last choice is always *Other*, with a name typed in;
- the **items**, each of a kind with its own statuses:

  | kind | statuses | on the board |
  |---|---|---|
  | `error` | new, accepted, clarifying, confirmed, planned, in_progress, shipped, declined, forwarded, duplicate | yes, unless written as private |
  | `feature` | new, accepted, clarifying, under_review, planned, in_progress, shipped, declined, forwarded, duplicate | yes |
  | `proposal` | the same | yes |
  | `inquiry` | new, clarifying, quoted, accepted, in_work, delivered, declined, forwarded | never: between the person and the team |
  | `support` | new, in_progress, clarifying, solved | never: a question to the team (*Help*, below) |

  What a person reads for them: `accepted` is *Accepted*, `clarifying`
  *Questioned* (the team asked the sender something), `confirmed`
  *Verified*, `declined` *Rejected*, `forwarded` *Forwarded to email* (the
  conversation goes on by email with whoever is in charge);
- the **standard replies**: a text the team sends with one click and the
  status the item takes with it ("Thanks for your feedback entry. We could
  reproduce the problem and will inform you when the bug is fixed." →
  `confirmed`). A dozen come with the portal, in every language the
  applications are translated into (`reply_texts.json`); the team changes,
  adds and removes them (`/v1/admin/replies`), and `POST
  /v1/admin/items/{id}/comments` takes a `status` so the answer and the
  status are one call. A reply's `body` is its English text and `texts` the
  same in other languages, by language tag. An item keeps the `language`
  its sender's app spoke (only the team reads it), and the team's app sends
  the text in that language;
- each item's **thread**: the comments, the team's answers, the team's
  internal notes (read by the team alone) and every change of status as an
  entry of its own;
- the **votes** (one a person), who **follows** what, and up to which entry
  each person has **read** an item, which is what the app's unread badges
  count;
- the **attachments**: a screenshot, a log. Their names are part of the
  report; their bytes are files under `DATA_DIR/feedback/`, read by the
  author and the team only, and always handed over as a download.

**Who is asking:**

| | |
|---|---|
| anyone | reads the products, the public board, an item with its thread, the roadmap. **No sign-in.** |
| a signed-in person | `Authorization: Bearer <access token>` of the account's sign-in (*One sign-in for every service* - the UltraAccount application's session): writes items and comments, votes, follows, reads their own private items and attachments |
| the team | `Authorization: Bearer <session>` of an operator signed in at the portal (`POST /v1/operators/signin`, *The operator's staff*) whose roles open the conversations: `admin`, `support`, `moderator`, `reviewer` and `programmes` write, `auditor` reads, the others are refused, and the roles are the account's at each call. Or `Authorization: Bearer <staff token>` (`FEEDBACK_STAFF_TOKEN`): an admin with no person behind it, for a script; unset, there is none |

A person is the portal's own account: the token is looked up where it was
issued, an item names its author's account, and what others read beside a
person's words is the name they gave the account - never the email address
or a part of it (an account without a name is *User* and four characters).
Some fields of a form are private whatever the item is: `system` (what the
machine reported about itself), `output` (a log), `contact` and `budget`.
The author and the team read them; the board does not.

**Mail** goes out by the portal's own (`SMTP_URL`, `MAIL_FROM`): an answer
of the team (never an internal note) is mailed to the item's sender, at the
account's address as it is then, in the item's language (`mail_texts.json`),
unless they turned that off (`PUT /v1/me/settings`); and `POST
/v1/admin/items/{id}/forward` mails an item to a colleague with the sender
as Reply-To and marks it `forwarded`. Where the portal has no mail server -
a developer's machine, which prints its mail - the board sends and prints
nothing, and a forward answers 503 `no_mail` rather than mark an item as
sent on.

**An erased account** (*Leaving an account*) leaves what it wrote on the
board, as *Former user*; a `contact` field it filled in is removed, and so
is its choice about mail. Its conversations of *Help* are emptied at once.

### Help

A question to the team is an item of the kind `support`
(`feedback/conversations.py`, 0.37.0): one conversation, from the question to
*Solved*, which nobody reads but the person and the team. It is never on the
board, in a search, in a count or in `/v1/kinds`; an application from before it
was there is not shown it, and has to ask for it (`?help=1`, `kind=support`).

- **What it is about is picked**, not guessed: `order:<number>`, `storage`,
  `account`, `app:<id>`, `decision:<what>:<id>` or nothing of these. It has to
  be the person's own; somebody else's order and none at all read the same.
- **From an account or from an address.** UltraFeedback writes as the account
  that is signed in. Whoever cannot sign in, or has no account, writes at
  **`/help/`** in the browser: they give an address, get a link that is good
  for a day, and the conversation has a page of its own with a secret, which
  each answer's mail leads back to. The page says the same whether or not there
  is an account with the address, and has the limits of the account's doors
  (*The account's doors*). *Get help* on a purchase, on a suspended app or on
  stopped storage opens the page with the right thing chosen.
- **The team knows who is talking** (`help.trust`): `account`, `address` (somebody
  proved to read it) or `nothing`. What may be done for them follows from that
  (*Helping people*).
- **Answers before the question.** A standard reply for *Help* the team marked as
  *may be shown* is offered while a question is written, when its words fit
  (`POST /v1/help/answers`).
- **Nobody answers over a colleague.** The team's application says which entry
  it read last; when somebody else wrote since, the answer is refused with 409
  `answered_meanwhile`. Who has a conversation open is told to the others.
  `PUT /v1/admin/items/{id}` takes `assignee_was`, who had it when it was read:
  what a colleague took since is answered 409 `assigned_meanwhile`.
  `GET /v1/admin/items?assignee=<name>&or_nobody=1` lists one's own and nobody's.
- **The team searches whole conversations** (`GET /v1/admin/items?q=`): the title, the
  first text, the answers and the notes. The board's search has the first two.
- **A solved one opens again** with the person's answer for 30 days, and after
  that a new one names it (`continues`).
- **It is not kept for ever.** `HELP_KEEP_DAYS` (730) after it was solved the
  words, the files and the address are removed (`feedback maintain`, part of the
  daily run), and so they are when nobody wrote a word in it for as long, solved
  or not. That there was a conversation, when and about what kind of thing stays
  for the counting. An erased account takes along what its address wrote without
  a sign-in.

The admin site lists the items read-only and edits the products and the
standard replies.

#### The mailboxes

support@, abuse@, dsa@, privacy@ and security@ are read by the portal
(`feedback/mailboxes.py`, `ultrastore-portal feedback mail`, every five minutes:
*The timers*), each one that is set up with `MAILBOX_SUPPORT`, `MAILBOX_ABUSE`,
`MAILBOX_DSA`, `MAILBOX_PRIVACY` or `MAILBOX_SECURITY`. A mail is a conversation
like any other, with the channel `mail` and the mailbox it came to
(`GET /v1/admin/items?mailbox=abuse`), and the team's answer goes out as mail from
that mailbox.

- **A mail proves nothing.** Anybody can write any address into one, so the trust
  is `nothing`: no account is opened from it, and nothing is done to one. The
  answer's last lines say where somebody proves the address, `/help/`. Nor does a
  mail count as one of the questions an address may ask there in a day.
- **Answers find their conversation** by the mails' Message-IDs, and only from the
  conversation's own address. Somebody who was copied in begins a conversation of
  their own; a note in it names the other one. What was quoted under an answer is
  left out.
- **Where the answer goes** is the mail's *Reply-To* when it has one; a note says
  so, with the address it came from.
- **What is not taken stays unread in the mailbox**: automatic answers, what the
  mail server calls spam, and in support@ newsletters and lists. In the other
  mailboxes a report or a notice may well come from such a system, so there it is
  taken. What is taken is marked as read. **Nothing is ever deleted there**: how
  long a mailbox keeps its mails is set where it lives, and has to fit
  `HELP_KEEP_DAYS`.
- **A flood**: an address begins five conversations a day, and what it writes after
  that goes into the last one; from 50 mails a day on it stays in the mailbox. A
  mailbox gives at most 500 mails a day; the rest waits.
- **Files** come along as far as `FEEDBACK_MAX_ATTACHMENTS` and
  `FEEDBACK_MAX_ATTACHMENT_MB` allow; a note names the others, and so it does for a
  mail over 30 MB. A mail that is only a web page is read as its words, with the
  address behind each link.
- **A mail of ours that comes back**, or that the mail server did not take, is
  noted in its conversation, which waits for the team again.
- **The portal writes nothing by itself**, no "we got your mail" either: it would go
  to whoever's address somebody wrote into a mail. Whether a notice under the
  Digital Services Act needs such a receipt is a question for the lawyer
  (*Questions for a lawyer* in the proposal); the team's first answer is one.
- **When a mailbox cannot be read** for more than an hour, *Waiting* says so to
  everybody who answers (`notices`), and the run ends as failed.

The mailbox is spoken to over IMAP with a name and a password, always over TLS
(only a server on the same machine is spoken to without). A mail service that
takes nothing but OAuth, such as Microsoft 365, cannot be read this way. The mail
server of `SMTP_URL` has to let the portal send from these addresses.

## ULTRA OS News

The project's own news - a release, an update, a security notice, an event,
something from the community - in one place, where everybody reads it: the
store's web pages (`/news/`, a post at `/news/<slug>/`), an Atom feed for
any feed reader (`/news/feed.atom`), and the JSON service the desktop's
**ULTRA OS News** widget reads (`Apps/UltraDesktop`, the widget board;
`kUltraNewsUrl` in `UltraDesktopWidgetFeeds.h`). The posts are rows of the
portal's database (`news/models.py`, `Post`), so they live in the same
MySQL or PostgreSQL database as the store and are backed up with it.

**Writing.** The operator's staff write on *ULTRA OS News* in the
operator's pages (`/operator/news/`): a title, an address (made from the
title when left empty, fixed once published), a category, a summary of one
or two sentences - what the widget and the lists show - the post itself in
plain text, and a *Read more at* link where the post should lead instead of
its own page (a release's notes). *Save* keeps a draft; *Save and publish
now* publishes; a *Published from* time to come schedules it - it appears by
itself then, with nothing to run. *Off the lists from* ends a post that is
over (a maintenance window, an event): it leaves the lists and the feed,
and its page stays. *Pin* keeps a post first in every list while it is
live; *Withdraw* makes a published post a draft again; *Delete* removes it.
Every one of these is written to the audit log (`news.create`, `news.edit`,
`news.publish`, `news.unpublish`, `news.pin`, `news.unpin`, `news.delete`).
Writing is the role's `news.post` - an admin's and a reviewer's; support
and an auditor read the list. A draft or a scheduled post can be read
ahead at its address by the staff only.

**Pictures.** Once a post is saved, its page in the operator's pages takes
pictures (PNG, JPEG or WebP, at most `MAX_IMAGE_MB`), converted like the
store's (`store/pictures.py`: a WebP master and WebP / AVIF variants under
`media/news/`, the upload itself never published). One of them is the
post's **cover**: on top of its page, beside it in the list, in the JSON
service (`image`), in the Atom feed (an `enclosure` link) and beside a
pinned post in the desktop's widget. Any of them stands in the text on a
line of its own, the line its row shows:

    ![The new desktop](picture:12)

The page draws it there, wide, with the caption under it; a line naming a
picture of another post draws nothing. Removing the cover leaves the post
without one (`news.picture.add`, `news.picture.remove`, `news.cover` in the
audit log).

**Reading.**

| | |
|---|---|
| `GET /news/v1/posts` | the live posts, pinned first, then the newest: `?category=` (`announcement`, `release`, `update`, `security`, `event`, `community`), `limit=` (20, at most 50) → `{title, link, updated, posts: [{id, slug, title, summary, category, category_name, pinned, published, expires, updated, url, link, image}]}`; times in UTC (`2026-12-16T10:00:00Z`), `link` where *Read more* leads (the post's `url` when it names none); `image` the cover, `{id, caption, width, height, url, thumb, small, markup}` (`url` the largest WebP, `thumb` 320 px wide, `small` 144 px), or null. 400 for an unknown category |
| `GET /news/v1/categories` | `[{id, name}]` |
| `GET /news/feed.atom` | the same posts as Atom, each with its `<category>` |

Both answers carry an `ETag` and `Cache-Control: public, max-age=300` and
answer `304` to `If-None-Match`: every desktop asks every half hour, and
most of the time nothing has changed. The tag changes with any edit and
every minute, so a scheduled post or an ended one shows within the minute
the time comes. The published posts are in `/sitemap.xml`.

**The desktop editor.** *ULTRA OS News Admin* (`Apps/UltraNewsAdmin`)
writes the same posts from the desktop. It signs in like the team's other
applications (`POST /v1/operators/signin`, *The operator's staff*) and
sends the bearer to the service under `/news/v1/admin/`, which checks the
same `news.post` permission and writes the same audit log:

| | |
|---|---|
| `GET /news/v1/admin/me` | the operator, and `may_write` |
| `GET /news/v1/admin/posts` | every post, drafts too: `?state=` (`draft`, `scheduled`, `live`, `ended`), `category=`, `q=` |
| `POST /news/v1/admin/posts` | a new post (`publish: true` publishes it at once) → 201 |
| `GET`, `PUT`, `DELETE /news/v1/admin/posts/<id>` | one post: read, change, delete |
| `POST /news/v1/admin/posts/<id>/publish`, `.../unpublish` | publish (now, or `{at}`), withdraw |
| `POST /news/v1/admin/posts/<id>/pictures` | a picture: `multipart/form-data`, `image` and `caption` → 201, the picture |
| `PUT`, `DELETE /news/v1/admin/pictures/<id>` | a picture's `{caption}`; removed |

A post comes with its `pictures` and its `cover` (an id, or null); `cover`
in a `PUT` makes one of its pictures the cover, null none.

A field the form refuses answers 400 `invalid` with the reason; a
signed-out bearer 401, a role without `news.post` 403.

## Cloud storage

How much an account may keep online and paying for more (0.22.0), and the
files themselves (0.24.0), `storage/`. The portal decides and sells the
**amount**, keeps the **tree** - folders, names, sizes - and holds everyone
to the limit; the **bytes** lie in a bucket of an object storage,
Cloudflare R2 first, and go between it and the application without passing
the portal.

### The amounts

**The variables**, on `/operator/storage/` (an admin's to change, every
change in the audit log):

| | |
|---|---|
| Free storage | what every account has without paying, in gigabytes, decimals allowed; **5** until it is set |
| Currency | of every offer; EUR until it is set |
| Large files in ChatCube | the largest file ChatCube sends through its owner's storage, in megabytes (1024 are a gigabyte): one for the accounts that pay for an offer, **2048** until it is set, and one for those that do not, **0** - none; whoever pays never has less than whoever does not (*A file for somebody else*) |
| The offers | each a size in gigabytes with a name, a price a month, a price a year, or both, a first and a last day, and offered or not. The first ones are below |

The same is set in UltraCloud Admin, whose page *Plans* is this one: a plan
there is an offer here.

**The first offers** (decided 2026-12-29) come with the database
(`migrations/0006_first_offers.py`), by the month alone, VAT included; a size
that a portal offers already is left as it is there:

| | Storage | A month |
|---|---|---|
| Free | 5 GB | - |
| Mini | 20 GB | 0.99 EUR |
| Basic | 100 GB | 2.49 EUR |
| Plus | 500 GB | 9.99 EUR |
| Premium | 1 TB | 19.99 EUR |
| Business | 2 TB | 35.99 EUR |
| Business Pro | 10 TB | 179.99 EUR |

- **Nothing shows before there is a storage** (*Connecting Cloudflare R2*,
  below): no `/storage/` page, no line on the account's page, and
  `GET /v1/storage/plans` says `connected: false` and lists no offer - so
  nobody pays for what is not there. Without a store that can sell
  (*Buying*) every account has its free amount and no offer is shown; an
  offer no larger than the free amount is left out.
- **An offer is the whole amount, not a top-up.** 100 GB are 100 GB, the
  free ones included. An account's limit is the free amount or the largest
  amount it has paid for, whichever is more.
- **Bought for an account, by the month or the year**: whoever buys is
  signed in. It is an order as any other (*Buying*): the payment provider,
  the receipt, VAT and the invoice, the renewals, a refund and a chargeback
  are the same code. The limit is there when the provider's report is in,
  and it lasts until the paid period and the grace days
  (`ULTRASTORE_PORTAL_GRACE_DAYS`) are over.
- **A running subscription keeps its size, its name and its price.** Whatever
  is changed of an offer is for new buyers; so is its end, whether it was
  switched off or its last day has passed.
- **An offer is sold from its first day up to and including its last one**
  (days are those of UTC); an empty day sets
  no limit. **On one day a size is offered once** - the portal refuses a
  second one -, because `/storage/<GB>/monthly/` leads to the offer of that
  size that is sold today. So a new price from the first of February is: the
  offer there is gets 31 January as its last day, and one of the same size
  with the new price begins on 1 February.
- **An offer that was bought is not deleted**: it is part of the books. It
  ends, or is switched off. One nobody bought can go.
- **Another size is another subscription**, paid from today. The one before
  is cancelled as soon as the new one is paid; nothing of it is refunded,
  and its amount stays until its period ends. If the provider does not
  accept the cancellation, the order carries a note, the log a warning, and
  the buyer's page says that two amounts are being paid for.
- **Nothing is deleted when a limit shrinks.** What is there can be
  fetched, moved and deleted; new files are refused until there is room.
- **The money is the store's**: the whole net, with no publisher's share and
  no payout, and no affiliate earns on it. Every storage order names one row
  of the App table, of the kind `storage`, that is made for the first order
  and is in no list, no catalog and no other checkout.

A discount for the time left on the plan before is not there.

### One account

The storage is the operator's, and so is the say over each account's part
of it (`storage/accounts.py`, 0.32.0). `/operator/storage/accounts/` opens
one account by its *exact* address with a reason in words, which the audit log
keeps, for an hour in that browser. Whoever reads the audit log as well -
admins and auditors - sees the list of who keeps how much, the most first,
with what each may keep and why so much, and of it the accounts that are nearly
full, over their limit, have an amount of their own or are stopped. On one
account's page the operator decides:

| | |
|---|---|
| An amount for this account | in the place of the free amount, more or less than everybody has - 0 too -, for good or until a day. An admin's to set |
| Stop new files | the account stores nothing new and buys no storage: `/v1/storage/upload` answers `stopped` (423), and an upload on its way does not become a file. An admin's and support's |

- **What is paid for is not taken away.** The limit is the larger of the
  account's own amount and what it pays for. A stopped account's
  subscription goes on: ending or refunding it is the order's page.
- **Nothing is deleted**, by neither. What an account keeps can be fetched,
  moved and deleted, also when it is over its limit or stopped.
- **The person is told** when their account is stopped, with the reason, by
  mail and on `/storage/`, and when it is allowed again. Both name the
  address to write to, `SUPPORT_EMAIL`; an answer to the mail goes there too.
- **Every change has a reason** and stands in the audit log; an account's
  page shows its own. An amount's reason is for the staff alone.
- **The staff sees how much, not what**: sizes and the number of files, no
  name of one.

### The files

An application asks with the token of a sign-in that was granted the scope
`cloud_storage` (*One sign-in for every service*); the token of a service a
person merely signed in to reads how much there is and none of it. A path is
`/Photos/2026/a.jpg`, `/` the top. All are a `POST` with a JSON body, so that
no name of a person's file stands in a web server's log:

| | |
|---|---|
| `/v1/storage/list` | `{path, after?}` → `{folder: true, items: [{name, folder, size, modified}], next}`: a folder's content, a thousand at a time; `next` is the `after` of the next page, null at the end. Of a file: `folder: false` and the file |
| `/v1/storage/folder` | `{path}` → `{item, created}`; one that is there already is the answer too |
| `/v1/storage/upload` | `{path, size, modified?}` → `{upload, method, url, headers, expires_in}`: room for a file of this size, and the link to store it. `modified` is the file's own date (`2026-12-23T10:00:00Z`), which it keeps; without one it is the day it was stored |
| `/v1/storage/finish` | `{upload}` → `{item}`: the file is there, in the place of one that had the name before. Asked twice it answers the same |
| `/v1/storage/cancel` | `{upload}` → `{cancelled}`: the room is free again |
| `/v1/storage/download` | `{path}` → `{method, url, headers, expires_in, size, modified}`: the link to fetch it |
| `/v1/storage/move` | `{from, to}` → `{item}`: another name, another folder, or both; never over something that is there |
| `/v1/storage/delete` | `{path}` → `{deleted}`: a file, or a folder with everything in it |

The request the link is for is the application's own, to the storage, with
the method and exactly the headers named - and **without the account's
token**, which is not the storage's to see.

What an application acts on: `storage_full` (507, with `used_bytes`,
`limit_bytes`, `needed_bytes` and `url`, the page to get more),
`too_large` (413, `most_bytes`), `not_uploaded` (409: the file has not
arrived), `upload_ended` (409: another upload to the same place took over, or
a day went by), `not_found`, `exists`, `is_a_folder`, `not_a_folder`,
`folder_gone`, `bad_name`, `insufficient_scope` (403: sign in again),
`stopped` (423: the account stores nothing new, and the text says why),
`unverified` (403), `not_connected` (503), `storage_unreachable` (502: try
again), `too_many_requests` (429).

- **The limit is binding.** Nobody gets a link for more than fits, an upload
  counts from the moment its link is handed out, and a link is for one
  object of exactly the size agreed, once, for fifteen minutes to begin
  with it. What was stored is measured before it becomes a file.
- **The bucket's key never leaves the server**, and an object's name in the
  bucket is chance: neither whose it is nor what it is called stands there.
- **One file has less than 5 GB**, what the storage takes in one request;
  an account at most 200,000 files and folders.
- **Deleted is deleted**: the object goes with the file, and with the
  account when that is erased (*Leaving an account*).
- **Not encrypted end to end.** The storage encrypts what it keeps, and the
  way there is TLS; but whoever runs the portal can read a file. An
  application that promises more encrypts it before storing it - the portal
  never looks into one. No page of the staff shows a file's name.
- **An application in a browser** needs the bucket to allow its origin
  (CORS, set at the storage) beside this service; the desktop's do not.

### A file for somebody else

ChatCube sends a file up to 64 MB through its relay. A larger one goes
through the sender's storage (`storage/sharing.py`): ChatCube encrypts it,
stores it, and puts into the message the key - and the file's **word**, by
which the receiver gets it, who needs no account and no storage.

| | |
|---|---|
| `/v1/storage/share` | `{path}` → `{share}`: the word, 43 letters and digits of chance; asked again, the same. A file, not a folder |
| `/v1/storage/unshare` | `{path}` → `{unshared}`: the word opens nothing any more, the file stays |
| `/v1/storage/shared` | `{share}` → `{method, url, headers, expires_in, size}`, **without a token**: the link to fetch the file |

What an application acts on beside the errors above: `not_in_plan` (403,
with `url`: this account sends no file through the cloud), `too_large` (413,
`most_bytes`: the account's largest), and of a word `not_found` (404: the
file was deleted or taken back), `stopped` and `account_closed` (410).

- **No address to pass around.** A word is worth something to an
  application that asks with a `POST`; there is no page, and what it leads
  to is a download under the name `file` that ends in fifteen minutes. The
  portal is nobody's web space.
- **The portal cannot read what ChatCube sends**, nor say to whom: the
  bytes are encrypted before they arrive, their name is chance, and the key
  is in the message, which is encrypted end to end. What it knows is how
  large a file is, since when it is there, how often a link was asked for,
  and - as any server - the address that asked.
- **It counts in the sender's storage** and stays until it is deleted: with
  the message for everybody, by the sender's ChatCube after the time they
  chose, or with their account.
- **A plan that ends takes nothing back**: what was sent can still be
  fetched; a new large file is not sent.
- **A file that was reported can be stopped**, on `/operator/storage/`, by
  its word and with a reason for the audit log (administrators and
  support): nobody fetches it any more, and its account cannot share it
  again. A closed or suspended account's files are not handed out either.

### Connecting Cloudflare R2

1. In Cloudflare's dashboard, *R2 Object Storage*, make a bucket for the
   accounts' files and nothing else. Its **jurisdiction** - the European
   Union - is chosen here and cannot be changed later. No public address, no
   custom domain: the files are reached through links alone.
2. Make an **API token** for it: *Object Read & Write*, for this bucket only.
   It shows an access key ID, a secret access key and the address of the S3
   API - for a bucket of the European Union the one with `.eu.` in it.
3. Set them where the portal's other secrets are
   (`deploy/ultrastore-portal.env.example`), and start it again:

   ```
   ULTRASTORE_PORTAL_STORAGE_ENDPOINT=https://<account id>.eu.r2.cloudflarestorage.com
   ULTRASTORE_PORTAL_STORAGE_BUCKET=<the bucket>
   ULTRASTORE_PORTAL_STORAGE_ACCESS_KEY_ID=
   ULTRASTORE_PORTAL_STORAGE_SECRET_ACCESS_KEY=
   ```
4. **Try it:** `ultrastore-portal storage check` stores, fetches and deletes
   a small object and attempts what a link must not allow - a longer file, a
   second one, the bucket without a link. It says what is wrong, or that all
   of it holds.
5. The daily timer (*The timers*) has `ultrastore-portal storage maintain` in
   it as soon as the settings are there: it writes down how much the bucket
   holds (*What it earns and costs*), ends uploads nobody finished and deletes
   what the storage did not answer for.
6. A look at the free amount and the offers on `/operator/storage/`: they are
   sold from here on.

`ultrastore-portal storage compare` holds the bucket beside the portal's own
books: files whose object is missing, and objects nobody knows. It deletes
those only with `--delete-unknown`: a portal set up on another one's bucket
knows none of them. **The database is what says which object is whose file:**
back it up, or the bucket's content cannot be told apart.

**Another storage** with the S3 API (AWS, a provider in Europe, MinIO on
one's own server) is other settings, `ULTRASTORE_PORTAL_STORAGE_REGION` among
them where it has regions - once the objects have been copied to it under
the same names. Nothing in the code is Cloudflare's own.

**Verified** against a storage on the same machine (`tests/s3_stand_in.py`,
which reckons every signature by itself and was itself tried with Amazon's
own library), and the signature against the examples Amazon publishes.
**Not yet against Cloudflare**: that is what step 4 is for.

**Not built:** files of 5 GB and more (in parts), links that open in a
browser to share a file with others, older versions of a file, a page to see one's files in the browser.

### What it earns and costs

What the storage brings in and what its hosters cost, for any range of days
(`storage/economics.py`, `storage/hosters.py`, 0.32.0). It is shown by
**UltraCloud Admin** ([`Apps/UltraCloudAdmin`](../../Docs/UltraCloudAdmin/README.md)),
an application of the team's, which asks for it with an operator's session:

| | |
|---|---|
| `GET /v1/storage/admin/economics?from=&to=&step=` | the figures of a range - income, cost, result, who pays, what is kept -, the same for the range before it, their course by `day`, `week` or `month`, the cost by hoster, the packages, and what there is now. Without `from` and `to` it is this month up to today; without `step` up to 45 days go by the day, up to 200 by the week, more by the month. A range has at most ten years, by the day at most 400 days |
| `GET /v1/storage/admin/hosters` | the hosters with all their prices, and what the payment provider keeps |
| `POST …/hosters`, `PUT`, `DELETE …/hosters/<id>` | a hoster: its name, and what its endpoints end with |
| `POST …/hosters/<id>/prices`, `DELETE …/prices/<id>` | its prices from a day on; the price of a day that has one is corrected |
| `PUT /v1/storage/admin/payments` | `{percent, fixed}`: what the payment provider keeps of a payment |
| `GET /v1/storage/admin/plans` | the offers (*The amounts*) with their state today and the subscriptions that run on them, whether the store sells at all, and what holds for everybody |
| `POST …/plans`, `PUT`, `DELETE …/plans/<id>` | an offer: `{gigabytes, title, monthly, yearly, starts, ends, active}`; a `PUT` leaves what it does not name |
| `PUT /v1/storage/admin/settings` | `{free_gb, currency, chatcube_paid_mb, chatcube_free_mb}`: all that is named, or nothing |

Every operator reads all of it; what changes something is an admin's
(`money.manage`) and stands in the audit log. The shapes are written at the
top of `api/storage_admin.py`.

- **Income is money that moved**: the payments of the range, refunds and
  chargebacks taken off, the VAT told apart. A year paid at once is income of
  the day it was paid. What the subscriptions that go on bring a month stands
  beside it. Payments in another currency than the storage's are listed and
  not added.
- **The cost is an estimate of the hoster's bill, not the bill.** It is
  reckoned from what the bucket held on every day and the prices of that day:
  a gigabyte for a day is the month's price divided by the days of the month,
  after what the hoster gives free. Cloudflare rounds each part of its bill
  up to the next gigabyte-month and the next million requests; this does not.
- **What the bucket held is written down once a day**, by `ultrastore-portal
  storage maintain` (*The timers*). A day the timer left out has what the day
  before had. Of the days before the first record nothing is known, and the
  answer says since when it is (`recorded_since`).
- **Requests are counted as they are made possible**: a file that arrives is
  one that writes and one that looks, a link to fetch a file is one that
  reads - also when it is followed twice, or never.
- **The payment provider's part** is two numbers the operator enters, a share
  in per cent and an amount a payment. They are 0 until somebody does, and
  the answer says so (`fees_known`).
- **A price has the day it begins**, so the past keeps the price it had. The
  prices of Cloudflare R2's Standard storage come with the database
  (`migrations/0008_cloudflare_r2.py`): 0.015 USD a gigabyte and month, and
  0.0185 USD from 2027-01-01, 4.50 USD a million writes, 0.36 USD a million
  reads, nothing for the traffic; 10 GB, a million writes and ten million
  reads a month are free. Cloudflare charges an account that was there before
  2027 the higher price from 2027-03-15 only: who has one moves the day. The
  rate, 1.0704 USD for a euro, is a number to look at as well.
- **A bucket somewhere else** is known by the end of its endpoint's host. One
  that nobody entered is entered by itself under that name, without a price;
  what it costs is then marked as not complete until a price is there.

## UltraVerify

Is this publisher really that company, and is this person 18? UltraVerify
answers it: the first two phases of
[`UltraVerifyDesignProposal.md`](../../Docs/Research/UltraVerifyDesignProposal.md),
which has the reasons and what comes after (`verify/`; the organisations since
0.35.0, the people since 0.36.0). It is **off**
until `ULTRASTORE_PORTAL_VERIFY=1`; off, no page, no link and no answer of it
exists, and nothing else of the store is different. *Before it goes live* are
the questions a lawyer answers first.

### The three questions

An organisation is confirmed when three questions are answered, and a person
decides on each: no program refuses or confirms anybody.

| Question | What answers it |
|---|---|
| **Does it exist?** | An operator looks up its entry in the official register or directory and writes down its register, number, name and address |
| **Is it really them?** | A **letter** with a code, to the address **in that entry** - the application is not asked for an address, so it cannot name one |
| **May this person act for it?** | They are named in the entry, or send a written authority; and an operator meets them in a **video call** with their identity document |

| Kind | Where it is looked up | Confirmed by |
|---|---|---|
| Company in a register | the company register | one verifier |
| Sole trader, freelancer | the trade licence, or VIES | one; the name in the entry is the name of the person who was met |
| Association, foundation, charity, church | the register of associations or foundations | one |
| School | the school directory of its state | one |
| University | the state's list of recognised universities | **two different ones** |
| Public authority | the state's directory of authorities | **two different ones** |

Beside the three questions, two things are looked up by the portal itself.
Neither confirms anything alone:

- a **VAT id** at VIES, the EU's service. *Valid* counts only when VIES also
  names the same organisation; another name is shown to the operator as a
  mismatch; a country that says no name (Germany is one) leaves it to the
  operator. No answer means *ask again tomorrow* and refuses nobody;
- a **website**, by a line in `/.well-known/ultraverify.txt` on it. The portal
  fetches it over https from public addresses only, follows no redirect,
  reads no more than a few lines and gives up after 10 seconds.

### A check, from the application to the mark

1. The applicant says what it is, its name, country, register and number, and
   how they may act for it (`/verify/new/`).
2. A verifier writes down the entry, and **prints the letter**. The code is on
   that page once and nowhere else - the database has its hash. Printing again
   makes another code, and the one before is worth nothing. The letter is
   German and English for German-speaking countries, English elsewhere.
3. The applicant enters the code: good for 60 days, for this check alone;
   after five wrong tries it is dead and another letter is asked for (three
   for one check).
4. The applicant says when a call suits them, the verifier sets the time and
   the address of a call (any video call; a room for this one alone). It is
   not recorded. Written down are the name, the birthday, the kind and country
   of the document and its last day - **never its number**, and no picture.
5. A written authority is a PDF, PNG or JPEG, encrypted as it arrives. It is
   deleted when the verifier has decided on it, after 14 days at the latest -
   also when UltraVerify is switched off meanwhile.
6. The verifier confirms. A name that is easily taken for one confirmed
   already is shown first (*Nordfertigunq* for *Nordfertigung*).

When the entry is written down again with another name, register or number,
who may act for it is decided anew, and with another address a new letter goes
out.

A **refusal** has a reason, which the applicant reads and may answer once;
another verifier decides then, and a second refusal is final. A check that
waits for the applicant for 90 days lapses. Nobody decides on a check of
their own.

**How long it holds.** A confirmation holds for 24 months; 60 days before its
end it is put before a verifier again, who reads the entry anew - a new letter
only when the address is another one. Until that is confirmed the public page
shows the entry it was confirmed with. A VAT id and a website are looked up
again within 6 months, and one that is not valid any more puts the confirmation
before a verifier as well. **When an organisation does not answer for 90 days,
its confirmation ends**; the mails say so.

An identity check holds until the document ends, ten years at most; the person
is told in time. One that ran out takes nothing away by itself, but no
confirmation is renewed before somebody whose authority was checked has one
that holds. When the document in a second call says another name, birthday or
country, the verifier says whether it is the same person; another person acts
for nobody the first one acted for.

**Who acts for it.** Somebody whose authority was checked can ask others by
mail to act for it as well (*Manage*): they need a video call and no
authority. The invitation is good for the account with that address, for 14
days, and is taken back there. When nobody is left who acts for it, it is not confirmed any more.

### People

Anybody from 16 on can have checked **who they are**, and with it **how old**.
A younger person is told, kindly, to let it be: a guardian speaks for a child
(phase 4), and nobody asks a child for a document.

| | What happens | Worth |
|---|---|---|
| **Video call** | as above: a time, a room, the document held into the camera | `met` |
| **Picture** | a photograph of the document, prepared on the person's device (`picture.js`, or the application): what it is for and the date across it, its number covered. A verifier looks at it and decides; it is encrypted as it arrives, and deleted with the decision, after 14 days at the latest | `seen` - whoever has somebody's document can photograph it |
| **Telephone number** | a code by text, good for ten minutes and five tries | `proven` - that it reaches them, not who they are |

Written down are the name, the birthday, the kind and country of the document
and its last day, sealed; of a telephone number a keyed hash and its last two
digits. One who is checked again with another name, birthday or country is put
before the verifier, as with a representative. A person sees and deletes each
of these on their page (`/verify/`).

**The mark.** An adult who wants it has *Identity checked* beside their name
under their reviews. It is beside **one** name, the one that was checked:
whoever changes the name their account shows loses the mark until the two match
again, under the reviews they wrote before as well. The page it leads to says what was checked and when, and no more than
the name already there. Nobody under 18 has one.

### What a service is told

A service that signs people in through the account (*One sign-in for every
service*) asks by scope:

| Scope | The answer |
|---|---|
| `age_16`, `age_18` | *yes* - or nothing |
| `verified_name` | the name in the document |
| `organisations` | the confirmed organisations the person may act for |

- **A "no" is never sent.** The scope is not granted and no claim is there, the
  same for somebody who is too young, for somebody who was never checked, for a
  check weaker than the service accepts (`verify_least` on the service's record;
  a video call, unless it says otherwise) and for somebody who would rather not
  say. Otherwise the question would find the children.
- **The person says yes on the consent page**, for our own services as well, and
  each time something new is asked for.
- **They see who was told** (`/verify/told/`) and end it there; it is looked up
  each time a service asks (`/oauth/userinfo`) and is not in its tokens, so it
  ends at once. The record of it is kept for 24 months.
- **A yes is to what was on the page.** After the proof was deleted, with another
  name on the next document, or when another person uses the account, the
  services are told nothing of the new check until the person said yes again.
- Only our own services may have these scopes as yet; the admin site refuses
  another (V10 of the proposal: outside services not before phase 5).

The answer is `verified_claims`, in the form of OpenID Connect for Identity
Assurance: `trust_framework` `ultraverify`, `assurance_level` the word from the
table above, and the day.

### A code to show

`/verify/show/`, and *Show it to somebody* in the application: one statement -
16 or older, 18 or older, their identity was checked, whom they may act for -
with the first name and an initial, as a QR code good for five minutes. It is
signed with an Ed25519 key made from `VERIFY_KEY`; whoever scans it needs the public keys of `GET /v1/verify/keys` and no network.
A telephone without the application opens the page the code is the address of.
That one was made is a line in the audit log; that one was checked is written
down nowhere (`deploy/nginx.conf` keeps the page's address out of the access
log). What a code cannot do is keep somebody from handing a friend
their telephone: the name is there to be asked for.

### The application

[UltraVerify](../../Docs/UltraVerify/README.md) (`Apps/UltraVerify`) does what a
person does under `/verify/`, in a window on their machine, signed in with the
session every ULTRA OS application shares: the desktop's client may ask for the
scope `verify` (`identity/migrations/0006_verify_scopes.py`). Its service is
`api/verify.py`, on the same functions as the pages; the calls are listed at the
head of that file. Without an account:

| | |
|---|---|
| `GET /v1/verify/organisations/<id>` | the public page's facts; 404 when it is not confirmed today |
| `GET /v1/verify/keys` | the keys codes are signed with, and how long one is good |

Everything else takes `Authorization: Bearer <access token>`: 401 without a good
one, 403 `insufficient_scope` for a sign-in from before the scope was asked for,
404 while UltraVerify is off.

### What the public sees

`/verify/o/<id>/`: the name, the kind, the register entry, since when and
until when, and what was checked, in words. Not the address and no person.
A publisher's pages and its shops carry the mark, which leads there. *An
organisation has it always, an adult who sells alone if they want to* -
"Identified person", without the name.

With UltraVerify on, this mark takes the place of the *Verified* badge that
the shops showed for every seller with **something typed into the VAT id
field**. With it off that badge is as it was.

### Publishers have to be verified

- **A new publisher** is approved once it points at a confirmed organisation
  one of its owners acts for, or at an owner whose identity was checked
  (*Verification* in the console).
- **One that was there before** has `VERIFY_PUBLISHER_MONTHS` (6) from the day
  UltraVerify was switched on, and is told by mail then and once more a month
  before the end. After that its **new** apps and products wait. What is on
  sale stays on sale, and updates of it are published as before.
- **An advertiser without a shop** is not asked.

- **An affiliate** is checked here too, and nothing of one who was there before
  stops for it (*Affiliates*).

### What is kept, and who opens it

- The name and the birthday of a person, their papers, and what a verifier
  notes (what the entry says, who signed the authority, how a VAT id is known
  to be theirs) are sealed with `VERIFY_KEY` (AES-256-GCM, bound to what they belong to). The
  database alone, or a copy of it, shows none of them.
- Not sealed, because it is public or typed by the person themselves: the
  organisation's entry - and **a sole trader's name is the organisation's
  name** - with the address the letter goes to, and the text of questions,
  answers and refusals.
- Only an operator with the role **`verifier`** and **two-factor sign-in**
  opens them, only for a check that is open and about that person, and every
  time is a line in the audit log. An `admin` cannot: the role gives it to
  nobody else, and the admin site does not have these tables.
- A paper is encrypted before it touches a disk: the portal and nginx
  (`client_body_buffer_size` in `deploy/nginx.conf`) keep the upload in memory.
- The audit log and the server's log hold ids, never what somebody typed.
- What the rest of the portal learns is `services.mark`, `acts_for`, `may_act` and
  `identified`, `people.is_called` and `person_hash`: whether, not who.
- An erased account takes its checks, proofs, papers and messages with it. An
  organisation stays confirmed while somebody else acts for it. A closed
  account keeps its proofs and loses its open checks.

### A database of its own

The tables have no foreign key into the rest of the portal: an account is a
number there. With `ULTRASTORE_PORTAL_VERIFY_DB` they are in a database of
their own, so that whoever may read the store's database does not hold these:

```
ultrastore-portal migrate --database verify
```

There is no command that moves them later: decide before the first check.

### Setting it up

```
openssl rand -hex 32                             # ULTRASTORE_PORTAL_VERIFY_KEY, backed up apart from the database
ultrastore-portal migrate                        # and --database verify, with one of its own
ultrastore-portal verify check                   # what is still missing
ultrastore-portal verify vat DE123456789 "Name"  # does VIES answer, and is it understood?
```

- **Two verifiers**: in the admin site (`/admin/`, *Users*), *Operator* ticked
  and the role `verifier`; each sets up two-factor sign-in on their account's
  page. One alone cannot confirm a university or an authority, and cannot
  settle a refusal that was answered.
- **`SELLER_NAME` and `SELLER_ADDRESS`**: the sender on the letters.
- **A telephone number** is proven only where the portal can send texts
  (`BUDGETSMS_...`); the limits are `AFFILIATE_TEXTS_PER_NUMBER_PER_DAY`,
  `AFFILIATE_TEXTS_PER_MONTH` and `TEXTS_PER_DAY`, one for both.
- An address of its own: DNS and a certificate for `verify.ultraos.eu`, the
  server in `deploy/nginx.conf`, `VERIFY_URL`.
- The daily timer (*The timers*) runs `verify maintain`; without it no paper
  is deleted on its 14th day and nothing is looked up again. It also looks
  whether a paper or a picture past its days is left anywhere, and **fails**
  when one is: watch the unit.

VIES's answers were written from its documentation and are read leniently;
nobody has seen a live one through this code yet. `verify vat` shows what
came and how it was understood.

### Before it goes live

From the proposal's §7, for a lawyer: the data-protection impact assessment
(L1, for everybody's data since the second phase and not for publishers alone),
the video call and the picture of an identity document (L3), what the word
*Confirmed* promises (L7), what the Digital Services Act asks of a marketplace
about its sellers (L4) and how long the record of a check is kept (L10). The
privacy declaration is a draft
([`UltraVerify.md`](../../Docs/Legal/Privacy/UltraVerify.md)).

## The operator's staff

An operator is a portal account with `is_staff` - the account a person
signs in with everywhere else, not a second kind. Three things make the
staff more than that flag (`accounts/roles.py`, `staff.py`, `two_factor.py`,
`operators.py`; 0.19.0, the roles by part since 0.37.0):

**Roles.** An operator has **one or more** roles (`User.operator_roles`), and
may do what any of them says. A role opens *parts* of the operator's work - a
page of a part that none of somebody's roles opens is closed (403) and not in
their menu - and allows changes in some of them:

| Role | Opens | Changes |
|---|---|---|
| `admin` | everything but UltraVerify's checks | everything there, and who is an operator |
| `support` | conversations, people, orders, reports, the store, the news | answers, helps an account, refunds up to a limit, handles reports, suspends an app, stops an account's storage |
| `moderator` | conversations, reports, the store, the news | answers, handles reports, suspends an app |
| `reviewer` | conversations, reports, the store, the news | answers, decides on publishers, releases and products, chooses the editor's picks, publishes the catalog, writes the news |
| `programmes` | conversations, the store, the programmes, the news, the figures | answers, the affiliates and the advertising |
| `finance` | orders, money, the programmes, the audit log, the figures, the plans | refunds, payouts, tax rates, cloud storage's plans, prices and amounts |
| `analyst` | the figures, the plans | nothing |
| `verifier` | UltraVerify's checks | decides on them, and opens what is sealed there (*UltraVerify*) |
| `auditor` | everything but UltraVerify's checks | nothing |

Operators from before keep their one role; the migration writes it into the
list, and an account without any became an admin there, which it was. From then
on an account without a role opens nothing.

A page shows an operator the controls of their roles and no other: a form
the roles may not send is not drawn, and where a whole card would be left
empty a line says that the role reads this and does not change it. The
templates ask `may` for that (`{% if may.review_decide %}`, the permission's
name with an underscore for the dot; `web/context.py`). The page is not the
guard: every view names the part it belongs to and what it changes
(`@operator_required("store", to="review.decide")`, `web/utils.py`) - one that
names none does not start - and every call of the JSON service asks the same.

**Who is an operator** is an admin's to say, on the **Staff** page
(`/operator/staff/`; `accounts/staff.py`). Somebody is *invited*: the mail goes
to their address, and whoever opens its link signed in with that address's
account becomes an operator with the roles of the invitation, which is good
for a week and once, and only while whoever sent it may say who is an operator.
An admin changes the roles of everybody but themselves,
one admin always stays, and an operator without a role left is none any more -
their sign-ins at the team's applications end. The page shows each operator's
second factor and where they are signed in, and signs them out. Each change is
in the audit log. The admin site (`/admin/`) stays a superuser's.

**Two-factor sign-in.** Any account can have a second factor, and **every
operator needs one**: `OPERATOR_TWO_FACTOR_DAYS` (14) after they became an
operator - or, for those who were one, after the migration - neither the
operator's pages nor the team's applications open until it is on. The first
page says so before. It is an authenticator app (TOTP, RFC 6238 -
UltraAuthenticator or any other) and eight recovery codes. It is set up on the
account's page (`/account/two-factor/`): the password, then the secret as text
and as a QR code (drawn by the portal's own `qr.py`), then the app's first code
turns it on and the recovery codes are shown, once - they are kept as hashes.
From then on the sign-in page takes the password and, on a second page
(`/account/signin/code/`), the app's six digits or a recovery code, which
is used up; nobody is signed in between the two, and a code is taken once.
That holds wherever a password signs in: a service's sign-in request
through the provider passes the same page, a closed account coming back is
asked too, and the admin site has no sign-in of its own (`/admin/login/`
leads to the account's). Somebody who is signed in there and is no operator
is led to the account chooser, to go on as another of their accounts or to
add one; the account they were signed in with stays. New recovery codes and
turning it off take the password again.

**A lost second factor** is taken off by two operators and 72 hours, never by
one of them alone (`accounts/factor_removal.py`):

1. An operator with `people.help` asks for it, from a conversation in which the
   person who lost it wrote - one the team began counts from their answer on.
2. **Another** operator confirms it, with a code of their own second factor.
3. The person is told by mail, in every browser that is signed in to the
   account, and in UltraFeedback - somebody who wants the account may read the
   mailbox as well.
4. For 72 hours one click on *That was not me* ends it. So does a sign-in with
   the second factor, or changing it: who has it has not lost it.
5. Then it is off, by the daily run or at the next sign-in. The password is
   still needed.

The link *That was not me* is the person's alone: in the conversation the team
reads that there was one, not where it leads.

An operator's own second factor takes two admins. The address of an account is
never changed for somebody: it would hand the account to whoever convinces the
team.

**The team's applications.** A desktop application of the team's -
UltraAdminSupport - holds no browser session. It signs an operator in
with the email and the password, and the second factor when the account
has one:

| | |
|---|---|
| `POST /v1/operators/signin` | `{email, password, totp?, recovery_code?}` → `{token, hours, operator}`. 401 `bad_credentials` (also an address that is not confirmed or an account that is closed); 403 `forbidden` for an account that is not an operator's; 401 `two_factor_required` when the code is missing or wrong; 403 `two_factor_missing` when the operator has none and the days without one are over; 429 `too_many` after ten tries in a quarter of an hour |
| `POST /v1/operators/signout` | `Authorization: Bearer <token>` → `{signed_out}`: the session is over on every machine; `false` for a token that is no session or one already over. UltraAdminSupport's *Sign out* calls it |
| `GET /v1/operators/me` | `Authorization: Bearer <token>` → `{id, email, name, shown_name, role, roles, permissions, areas, two_factor, two_factor_due}`; `role` is the roles in words, for an application from before there could be several |
| `GET /v1/operators/waiting` | `Authorization: Bearer <token>` → `{count, url, groups: [{kind, name, area, count, oldest, yours, url, items: [{id, title, by, since, url, target}]}], notices: [{kind, text, url}]}` (*What waits for the operator*) |

The token is 32 random bytes, kept as its hash, and names the account and
nothing else: it is good for `OPERATOR_SESSION_HOURS` (12), until it is
signed out, until the password changes, and for as long as the account is
an operator's - and the role is read from the account at every call, so a
changed role counts at once. It is the bearer of the feedback service's
team calls (*Feedback*). Only an operator signs in this way; everybody
else signs in to a service through the provider, where no application sees
a password (*One sign-in for every service*). The daily `accounts
maintain` removes the sessions a month after they were over.

### Helping people

What support does for a person, for the team's application
[UltraAdminSupport](../../Docs/UltraAdminSupport/README.md): the calls under
`/v1/support/` with an operator's session (`api/support.py`, which lists every
one; 0.37.0). The rules are the portal's, not the application's.

- **A person is opened from something** - a conversation, a report, an order -
  or with a reason in words, and every opening is in the audit log with it.
  There is no list of people: the search finds an *exact* address, order,
  receipt, licence, transaction, report or conversation. Searching is a `POST`,
  so that no address stands in the web server's log.
- **Who is talking decides what may be done** (`accounts/support.py`). In a
  conversation of a signed-in account: what the operator's roles allow. By an
  address somebody proved to read: a lost second factor, signing out
  everywhere, and the refund of an order paid for under that address. By nobody
  who is known: nothing.
- **Refunds** (`billing/refunds.py`): `support` gives back up to
  `SUPPORT_REFUND_LIMIT` (50) euros on one order, everything given back on it
  before counted. Above that it is asked for, and an operator with
  `money.manage` - `finance`, `admin` - makes it with exactly that amount or
  declines it; nobody decides on their own request. An order in another
  currency is always asked for, and so is one `support` paid for themselves.
- **A refund is made once.** The request names itself (`once`, kept with the
  payment): when its answer was lost and it comes again, it is answered and
  nothing is given back a second time - 409 `already_made` when the amount is
  another one.
- **What cannot be undone asks for the operator's own second factor again**: a
  refund, taking off a second factor.
- **Reports**: all a report says, what it is about, and the decision with a
  line for the reporter; suspending an app, removing a review, stopping a shared
  file by its link.
- **Not there, on purpose**: a password, another address, the names or the
  contents of somebody's files. An operator's account is helped by an admin.

### The desk

What the team decides beside people's questions, for UltraAdminSupport (`desk/`,
`api/desk.py`, 0.39.0). The portal's pages under `/operator/` do the same; both
call the same functions, so the rules, the mails and the audit log are one.

**The portal describes a page, the application draws it.** A kind of thing - a
publisher, a payout - is a class in `desk/` that says who reads it, which lists and
filters there are, what one of them holds and what may be done with it now. A new kind
needs no new application.

| | |
|---|---|
| `GET /v1/desk/kinds` | `{kinds: [{kind, area, name, lists}]}`: what this operator's roles open. A part that is switched off is left out |
| `GET /v1/desk/{kind}?state=&q=&offset=&limit=` | a list: `{kind, area, name, filters, filter, searches, rows: [{id, title, line, badges}], total, blocks, acts}` |
| `GET /v1/desk/{kind}/{id}` | one of them: `{kind, id, area, title, about, badges, version, page, blocks, acts}`. `page` is the same in the browser |
| `POST /v1/desk/{kind}` and `…/{id}` | `{do, fields, version?, code?}` → `{said, shown, letter}`. `shown` are blocks for this one time, a sealed name that was opened; `letter` is one to print, whose code is never shown again |
| `GET /v1/desk/{kind}/{id}/files/{name}` | a file: a release's build, a quarter's CSV |
| `POST` of the same address | a file whose opening is written to the audit log: a paper sent to UltraVerify |

| `area` | Kinds |
|---|---|
| `store` | `publisher`, `release`, `product`, `app` |
| `programmes` | `affiliate`, `affiliate_report`, `ad`, `campaign`, `placement`, `ad_policy`, `ad_setting` |
| `money` | `payout`, `affiliate_payout` (read by `programmes` too), `tax` |
| `verify` | `verify`, `organisation` |
| `audit` | `audit` |

- **A block** is one of `facts`, `text`, `notes`, `table`, `pictures`, `files`,
  `history`. A cell in it is `{text}`, `{label}`, `{at}`, `{amount, currency}`,
  `{link}` or `{parts}`, and may carry `{open: {kind, id}}`: numbers, days and money are
  written by the application, in its language.
- **`{label}` is the portal's own word** (`Label("…")` in `desk/`), which the
  application has in its languages. After a new one: `manage.py desk_texts` writes
  them into `Apps/UltraAdminSupport/ui/DeskTexts.cpp`, and they are translated there.
- **An act** is `{do, name, intro, tone, code, fields}`. It is offered only when the
  roles allow it and the thing is in the state for it, and both are asked for again when
  it is done: 409 `not_offered`. A product's and an ad's `version` names what was
  looked at: where its owner changed it since, nothing is done. With `code` it takes the
  operator's second factor once more: the payout through Skrill.
- **UltraVerify's pages name nobody** until somebody opens the name, and each opening is
  in the audit log. The person's own conversations are not linked to them either.


### What waits for the operator

`waiting.py` gathers in one place what somebody of the staff has to look at,
for the review queue's menu and for an application that warns
(`GET /v1/operators/waiting`, 0.27.0):

| `kind` | What waits | Who reads it (`area`) | Whose it is (`yours`) |
|---|---|---|---|
| `help` | questions of people that wait for the team | `feedback` | `feedback.answer` |
| `factors` | lost second factors a second operator has to confirm | `people` | `people.help`, and not who asked |
| `refunds` | refunds above somebody's limit | `orders` | `money.manage`, and not who asked |
| `ads` | direct ads, and the advertisements of products | `programmes` | `programmes.manage` |
| `apps` | releases of apps sent for review | `store` | `review.decide` |
| `products` | new products of the shops | `store` | `review.decide` |
| `publishers` | publishers who applied | `store` | `review.decide` |
| `affiliates` | affiliates who applied, with the programme switched on | `programmes` | `programmes.manage` |
| `reports` | problems somebody reported, with an app or with a review of one | `reports` | `reports.handle` |
| `verify` | UltraVerify's checks in which an operator has something to do, while it is switched on; no entry names a person | `verify` | `verify.decide` |

An operator is told of the parts their roles open and of nothing else; `yours`
says what they may decide, so an application warns a person of their own, and
`target` what an entry is (`{kind, id}`), for an application that opens it
itself. An entry's `id` stays the same
while it waits and is another when it is sent again: an application that
remembers the ids it told of tells of each once. `url` is the portal's page
where it is decided in the browser; `target` is where the desk decides it. `notices`
are what no entry stands for: advertising switched on with no policy in
force, a mailbox that could not be read for an hour (*The mailboxes*), and UltraVerify switched on without its key, a sender for its letters
or two verifiers. **UltraAdminSupport** (`Apps/UltraAdminSupport`) and
**UltraStoreAdmin** (`Apps/UltraStoreAdmin`) have it as their *Waiting* page;
UltraStoreAdmin asks every five minutes, UltraAdminSupport every minute.

### What is counted by the day

Two figures the operator's applications will ask for are kept from 0.37.0 on;
of the days before there is nothing to count:

- **The day a subscription stopped being renewed**, and by whom: the buyer, the
  payment provider, a refund, or another plan in its place
  (`Order.cancelled_at`, `cancelled_by`). The period that is paid runs on.
- **How often an app's packages were fetched on a day**, by system
  (`DownloadDay`) - a number, and nothing of who fetched one. It counts what was
  downloaded **on the store's pages**. The UltraStore application takes the
  packages of a free app directly from `/v1/packages/…`, which the web server
  answers alone, so those are not in it; the web server's log is where they
  could be counted.

## What is where on disk

Under `ULTRASTORE_PORTAL_DATA_DIR` (`./var` on a developer's machine):

| | |
|---|---|
| `media/apps/<app id>/` | icons and screenshots: the WebP masters and their AVIF / WebP variants (*The pictures*); public |
| `media/products/<app id>/` | a shop's pictures, the same way, and its samples; public |
| `packages/<sha256>.<format>` | every uploaded package; **never served** |
| `public/v1/` | the publish folder: `catalog.json`, `catalog.json.sig`, `packages/` (hard links into the package store), `restricted/` (a paid app's packages without a trial - served to a signed link only) |
| `static/` | `collectstatic`'s output |
| `feedback/<2 hex>/<sha256>` | the attachments of feedback items; **never served** - the portal hands one to its sender and the team |
| `verify/<id>` | the papers sent to UltraVerify, each encrypted under a key of its own; **never served**, and gone with the decision, after 14 days at the latest |

## Running

On a developer's machine, with SQLite and the mail printed to the terminal:

```
python3 -m venv .venv && .venv/bin/pip install -e .
export ULTRASTORE_PORTAL_DEBUG=1
export ULTRASTORE_PORTAL_PAYMENT_PROVIDER=test   # buying, with a button in the provider's place
.venv/bin/python manage.py migrate
.venv/bin/python manage.py seed_demo        # an operator, a publisher, eight apps, a review queue
.venv/bin/python manage.py runserver        # http://127.0.0.1:8000
.venv/bin/python manage.py test             # the tests, on SQLite
ULTRASTORE_PORTAL_DB=mysql://user:password@127.0.0.1:3306/db .venv/bin/python manage.py test   # needs '.[mysql]'; the user makes and drops test_db
```

`seed_demo` prints its three accounts (operator, publisher, an applicant);
it refuses to run without `ULTRASTORE_PORTAL_DEBUG=1`.

In production (`deploy/`: the environment file, the systemd units with their
timers, the nginx server):

```
python3 -m venv /opt/ultrastore-portal/.venv
/opt/ultrastore-portal/.venv/bin/pip install '.[server,mysql]'       # mysqlclient builds against libmysqlclient-dev
mysql -u root -e "CREATE DATABASE ultrastore_portal CHARACTER SET utf8mb4;
  CREATE USER 'ultrastore_portal'@'localhost' IDENTIFIED BY 'password';
  GRANT ALL ON ultrastore_portal.* TO 'ultrastore_portal'@'localhost';"
# /etc/ultrastore-portal.env from deploy/ultrastore-portal.env.example, then:
set -a; . /etc/ultrastore-portal.env; set +a
ultrastore-portal migrate
ultrastore-portal pictures                  # after an upgrade from before 0.20.0: the pictures as WebP and AVIF
ultrastore-portal createsuperuser           # the first operator, an admin; the others are made operators in /admin/
cp deploy/*.service deploy/*.timer /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now ultrastore-portal ultrastore-portal-daily.timer ultrastore-portal-payouts.timer
systemctl enable --now ultrastore-portal-mail.timer      # once a mailbox is set up (MAILBOX_SUPPORT and the others)
```

The first operator makes the others in the admin site (`/admin/`, *Users*:
*Operator* ticked), writes the first publisher terms there (*Terms
versions*), and commits the catalog's public key to `Apps/UltraStore/keys/`.
`ultrastore-portal publish_catalog` publishes from the command line.

### The timers

Much of what the store promises is done by nobody's click: a commission
approved, a payout made up that waited for new bank details, an account
erased when its days are over. Two systemd timers do it (0.30.0, `deploy/`),
and a third reads the mailboxes:

| | |
|---|---|
| `ultrastore-portal-daily.timer` | every day at 02:20 UTC: `ultrastore-portal maintain`. **It has to run** |
| `ultrastore-portal-payouts.timer` | on the first of a month at 03:20 UTC: `ultrastore-portal maintain --monthly`, last month's payouts to publishers and affiliates, made out for the operator to pay - no money moves. Leave it off to make them on the payout pages instead |
| `ultrastore-portal-mail.timer` | every five minutes: `ultrastore-portal feedback mail`, what is new in the team's mailboxes (*The mailboxes*) |

`maintain` is every module's own maintenance in one run, in this order:
`money maintain`, `affiliates maintain`, `shops remind` (*The seller is
told*), `accounts maintain`, `storage maintain` (once there is a bucket),
`reviews maintain`, `oidc cleanup`, `promote cleanup`, `verify maintain` (with
UltraVerify switched on), `feedback maintain` (*Help*). Each is still a command of its own, and
safe to run again. A part that fails keeps
none of the others from running; the run ends as failed, for `systemctl
--failed` and whatever watches it. The payouts start the day's maintenance
first and wait for it. A server that was off at the time runs both when it is
back.

```
systemctl list-timers 'ultrastore-portal-*'      # when each runs next
systemctl start ultrastore-portal-daily          # now
journalctl -u ultrastore-portal-daily            # what it did
```

**The operator sees when it does not run**: the first page of `/operator/`
says so when there was no daily run for two days, and names what failed in
the last one. A server with timers or cron lines of its own for the single
commands switches them off for these two (`store/upkeep.py`).

### Settings

All `ULTRASTORE_PORTAL_…`, from the environment:

| | |
|---|---|
| `BASE_URL` | the one root; `https://store.ultraos.eu` unless set |
| `ACCOUNT_URL`, `ACCOUNT_NAME` | the account's own root and the issuer (`https://account.ultraos.eu`); unset, the account lives under the store's root. What the account calls itself there (`ULTRA OS account`) |
| `ACCOUNT_CLOSED_DAYS` (365), `ACCOUNT_DELETION_GRACE_DAYS` (90) | the days a closed account is kept to be reactivated, and the days a deletion that was asked for waits; then the account is erased (*Leaving an account*) |
| `OIDC_KEY_FILE`, `OIDC_SUBJECT_SECRET` | the identity tokens' key as a PEM file, and the secret the subjects are derived with; unset, each is made once and kept in the database |
| `PROMOTE`, `PROMOTE_TOPUPS`, `PROMOTE_CURRENCY` (EUR) | advertising on (`1`); paying into a balance on (`1` - not before tax invoices); the one currency of balances |
| `OIDC_CODE_TTL` (120), `OIDC_ACCESS_TOKEN_TTL` (3600), `OIDC_ID_TOKEN_TTL` (3600), `OIDC_REFRESH_TOKEN_TTL` (90 days) | how long each lasts, in seconds |
| `ESCROW_KEY`, `RECOVERY_CODE_MINUTES` (10), `RECOVERY_CODES_PER_DAY` (5) | the key the recovery keys are sealed with: 64 hex digits (`openssl rand -hex 32`), kept out of the database, in every backup, never changed - unset, no recovery key is taken; how long a mailed code lasts, and how many go out for an account in a day (*Recovery keys*) |
| `ACCOUNT_PUZZLE` (`auto`), `ACCOUNT_MAILS_PER_ADDRESS_PER_DAY` (5), `ACCOUNT_REQUESTS_FREE_PER_HOUR` (5), `ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL` (300), `ACCOUNT_REQUESTS_MOST_PER_HOUR` (60), `ACCOUNT_PUZZLE_BITS` (18), `ACCOUNT_PUZZLE_MAX_BITS` (24) | the account's doors - making an account, the confirmation link again, a new password (*The account's doors*): `auto`, `always` or `off` for the puzzle; mails to one address in a day; requests one network has free in an hour, and all networks together before every request costs a puzzle; the most one network may make in an hour; where the puzzle starts and stops getting harder |
| `SIGNIN_TRIES` (10), `SIGNIN_FREE_FAILURES` (5), `SIGNIN_NETWORK_FREE_FAILURES` (20), `SIGNIN_NETWORK_MOST_FAILURES` (200) | signing in (*The account's doors*): tries in a quarter of an hour for one network at one account; wrong passwords in an hour an account may have had from anywhere, and a network at any accounts, before each further try costs the puzzle; and where that network is refused for the hour |
| `SECRET_KEY` | Django's secret; required outside `DEBUG` |
| `DB` | `mysql://…` (production), `postgresql://…`, `sqlite:///path` |
| `DATA_DIR` | the folder of *What is where on disk* |
| `MAX_PACKAGE_MB` (512), `MAX_IMAGE_MB` (8), `MAX_SCREENSHOTS` (8) | |
| `MAX_PICTURE_WIDTH` (1920), `MAX_PICTURE_HEIGHT` (1440) | the largest picture published - a screenshot's and a shop picture's detail view (*The pictures*) |
| `SMTP_URL`, `MAIL_FROM` | the mail; without `SMTP_URL` it goes to the log |
| `SUPPORT_EMAIL` | where a person writes about a decision on their account; `support@ultraos.eu` until it is set |
| `SIGNING_SEED`, `TRUSTED_KEYS`, `SEQUENCE_FLOOR` | the catalog's key, keys being rotated in, the sequence to count on from |
| `PAYMENT_PROVIDER` | the provider the store sells through: `stripe`, `skrill`, `test` (with `DEBUG` only), or empty: nothing is sold (*Payment providers*) |
| `STRIPE_SECRET_KEY`, `STRIPE_WEBHOOK_SECRET` | the Stripe account: a restricted key (`rk_…`) or the secret key (`sk_…`), and the signing secret of the webhook endpoint (`whsec_…`) |
| `STRIPE_API_URL` | `https://api.stripe.com` |
| `SKRILL_PAY_TO_EMAIL`, `SKRILL_SECRET_WORD`, `SKRILL_MERCHANT_ID`, `SKRILL_API_PASSWORD` | the Skrill merchant account; the API password for refunds and ending a recurring payment |
| `SKRILL_PAY_URL`, `SKRILL_API_URL` | `https://pay.skrill.com`, `https://www.skrill.com/app`; another host when Skrill gives a test endpoint |
| `LICENCE_SEED`, `GRACE_DAYS` (7) | the licence key, a subscription's grace |
| `SELLER_NAME`, `SELLER_ADDRESS`, `SELLER_VAT_ID`, `SELLER_COUNTRY` | the store as the seller on every invoice: its name, its address (lines separated by `\|`), its VAT id, its country (two letters). Until all four are set no tax is reckoned and no invoice written |
| `INVOICE_PREFIX` | what stands before an invoice's year and number (`UO-` gives `UO-2026-000001`) |
| `AFFILIATES`, `AFFILIATE_BASE_PERCENT` (5), `AFFILIATE_OWN_PUBLISHERS` (`ultra-os-project`), `AFFILIATE_OWN_SOFTWARE_PERCENT` (30), `AFFILIATE_OWN_HARDWARE_PERCENT` (10), `AFFILIATE_SUPER_PERCENT` (10), `AFFILIATE_LINK_DAYS` (90), `AFFILIATE_APPROVAL_DAYS` (30), `AFFILIATE_WINBACK_MONTHS` (6), `AFFILIATE_WINBACK_DAYS` (14), `AFFILIATE_HOLDBACK_PERCENT` (5), `AFFILIATE_HOLDBACK_MONTHS` (6), `AFFILIATE_PAYOUT_MINIMUM` (25.00) | the affiliate programme on (`1`); the base commission in percent of the net price, out of the store's fee (so not above it); the project's own publishers, comma-separated (empty: none), and what every sale of their software and of their hardware earns in all (0 to 50); the superaffiliate's share of a commission; the days a link counts, for its product and for binding a new customer; the days a commission waits; the months without a payment after which a customer can be won back, and the days after a link in which they must buy; the share of an approved commission held back (0 to 50; 0 holds nothing), for how many months from the sale; the balance from which a currency is paid out, a smaller one being carried |
| `BUDGETSMS_USERNAME`, `BUDGETSMS_USERID`, `BUDGETSMS_HANDLE`, `BUDGETSMS_FROM` (`UltraStore`) | the BudgetSMS account a text message goes through, all three or none, and its sender: up to 11 letters and digits, or up to 16 digits; without the account the operator confirms an affiliate's phone number |
| `AFFILIATE_TEXTS_PER_NUMBER_PER_DAY` (3), `AFFILIATE_TEXTS_PER_MONTH` (10), `TEXTS_PER_DAY` (100), `TEXTS_ALERT_EMAIL` | how many texts go to one number in a day and for one affiliate in thirty days; all texts of 24 hours together, past which none is sent, and who is mailed then (*A text message*) |
| `PAYOUT_HOLD_DAYS` (30), `PAYOUT_MINIMUM` (0.01) | the days a sale waits before its share can be paid out, and the least a payout is made for |
| `DELIVERY_ASSUMED_DAYS` (30) | the days after which a parcel that was sent and never marked delivered counts as delivered: the days of a share and of a commission on goods count from the delivery. One that was never marked sent is not paid out at all |
| `SHIP_REMINDER_DAYS` (3) | the days after which a seller is reminded by mail of a parcel that is not marked sent, and every week from then on; 0: never |
| `PAYOUT_DETAILS_HOLD_DAYS` (7) | the days no payout is made to a publisher or an affiliate who changed where their money goes, 0 to 60; 0: payouts do not wait, the mail is sent all the same |
| `STORE_FEE_PERCENT` (15) | the store's fee: the percentage of what a buyer pays that the store keeps, from 0 to under 100 with at most two decimals; the rest is the publisher's share. Written on each payment, so a change applies to later sales |
| `RESTRICTED_SECRET`, `RESTRICTED_TTL` (600) | a buyer's download link: nginx's secret and its seconds |
| `STORE_DOWNLOAD_PATH` | a path under the root where the UltraStore app is downloaded |
| `OPERATOR_SESSION_HOURS` (12) | how long an operator's sign-in at one of the team's applications lasts (*The operator's staff*) |
| `OPERATOR_TWO_FACTOR_DAYS` (14) | the days an operator has to turn two-factor sign-in on; 0: at once |
| `SUPPORT_REFUND_LIMIT` (50) | the euros an operator with the role `support` gives back on one order alone; 0: every refund is asked for (*Helping people*) |
| `MAILBOX_SUPPORT`, `MAILBOX_ABUSE`, `MAILBOX_DSA`, `MAILBOX_PRIVACY`, `MAILBOX_SECURITY` | the team's mailboxes, each `imaps://user:password@host/folder?address=abuse@example.org`, with `%40` for an `@` in the user's name; the folder is `INBOX` and the address the user's name unless they are given; unset, it is not read (*The mailboxes*) |
| `HELP_KEEP_DAYS` (730) | the days a solved question to the team is kept, at least 31; then its words, its files and the address are removed (*Help*) |
| `FEEDBACK_STAFF_TOKEN` | a static token that is the feedback team's admin with no person behind it, for a script (*Feedback*); unset, only signed-in operators are the team |
| `FEEDBACK_MAX_ATTACHMENT_MB` (10), `FEEDBACK_MAX_ATTACHMENTS` (8), `FEEDBACK_ITEMS_PER_HOUR` (20), `FEEDBACK_COMMENTS_PER_HOUR` (60) | the largest attachment and how many an item carries; what one person may write in an hour |
| `VERIFY`, `VERIFY_URL` | UltraVerify on (`1`); its own root (`https://verify.ultraos.eu`), unset: it lives under the store's root at `/verify/` |
| `VERIFY_KEY` | the key names, birthdays and papers are sealed with: 64 hex digits (`openssl rand -hex 32`), not `ESCROW_KEY`, kept out of the database, **never changed** and backed up apart from the database - without it what is sealed is lost; unset, no person can be checked |
| `VERIFY_DB` | a database of its own for UltraVerify's tables, like `DB`; unset, they are in the portal's. Set it before the first check (*UltraVerify*, *A database of its own*) |
| `VERIFY_PUBLISHER_MONTHS` (6) | the months a publisher who was there before has to be verified |
| `VERIFY_VIES_URL` | the EU's service for VAT ids |
| `ALLOWED_HOSTS`, `LOG_LEVEL`, `DEBUG` | |

## The code

```
ultrastore_portal/
  settings.py, urls.py, wsgi.py
  qr.py            a QR code from a text: the modules, and a picture of them as SVG or PNG
  urls_account.py  the addresses of the account's own host
  urls_verify.py   the addresses of UltraVerify's own host
  accounts/        the person: email as the sign-in name, the mailed proof; closure.py: closed, deleting, erased;
                   the operator's staff: roles.py (the parts each role opens, and what it may change), staff.py (who is an
                   operator: invitations, roles, sign-ins), totp.py and two_factor.py (the second factor),
                   factor_removal.py (a lost one, taken off by two), operators.py (the team's applications signing in),
                   support.py (who may open whose page from what, and the search)
  identity/        signing in for other services: OpenID Connect
    models.py      Client, SignIn, Consent, Grant, Code, Token, SigningKey, RecoveryKey, RecoveryCode
    provider.py    what a request may ask, what a code and a token are worth
    recovery.py    the recovery keys: sealed, listed, a code mailed, released
    keys.py        the RSA keys, the tokens' signatures, the subject secret
    views.py       the endpoints
    hosts.py       several hosts, one service: which addresses exist on which
    sessions.py    a sign-in as a record; the store's session ends with it; several accounts on one browser
    sso.py         the store signing in through the account
    management/commands/oidc.py   clients, keys, cleanup
  affiliates/      UltraAffiliates: models.py (AffiliateProfile, Boost, Click, OrderVisit, Binding, Attribution,
                   Commission, Holdback, AffiliatePayout, Sanction), services.py (the rules), verification.py (UltraVerify asked who they are),
                   links.py and forms.py (the links and the forms of the pages and of the application)
  promote/         advertising: UltraAds, phase 1
    models.py      Placement, Campaign, CampaignReview, DirectAd, Balance, LedgerEntry, TopUp, DayCount, Click, Attribution,
                   Keyword, PlacementBid, TermCount, PolicyVersion, PolicyAcceptance
    decide.py      which advertisement goes where: from the page, never from the person
    services.py    campaigns, the balance, counting and charging a click, an order counted back, reports
    direct.py      direct ads: what one may be, who sends it, the operator's decision, what the portal could tell
    listing_ads.py a product's advertisement: what waits, what was confirmed, the operator's decision
    policy_text.py the advertising policy as it is prepared
    management/commands/promote.py   cleanup, voucher, placements
  store/           the records and the rules
    models.py      Publisher, PublisherMember, TermsVersion, App, Screenshot, Release, Package,
                   Report, AuditEntry, CatalogSnapshot
    services.py    every change of state, each one audited: apply, decide, submit, review, suspend
    catalog.py     the catalog built, signed, counted and laid out
    pictures.py    an uploaded picture as WebP and AVIF at the layouts' sizes
    management/commands/pictures.py   what was uploaded before, converted
    packages.py    the package store: hashed on upload, checked, private
    queries.py     the one search the pages and the JSON service share
    constants.py   the fixed lists the catalog is written from (categories, systems, formats)
    admin.py       the admin site
  reviews/         an app's ratings and reviews: models.py (AppReview, Helpful), services.py (who may, the figures counted,
                   the reply, the votes, taken off the page), management/commands/reviews.py (the figures into the catalog)
  billing/         buying
    models.py      Order, Payment, VatRate, Invoice, Payout
    services.py    an order opened, the provider's report believed or not, the licence, renewals, refunds, the signed link
    split.py       the store's fee and the publisher's share of a payment, and of what a reversal gives back
    tax.py         VAT by the buyer's country, the rates, invoices and credit notes, a quarter's figures
    refunds.py     how much an operator gives back alone, and what is asked for above it
    payouts.py     what a publisher is owed, the payouts, marking one paid
    paid_to.py     where a publisher's or an affiliate's money goes was
                   changed: the mail, the days payouts wait, making them up
    licence.py     the ULIC1 token
    providers/     who takes the money, behind one interface: base.py (Provider, Purchase, Report), stripe.py (Checkout, the
                   signed events, refunds, subscriptions), skrill.py (Quick Checkout's form and signature, the refund and
                   recurring API), dummy.py (the test provider)
  news/            ULTRA OS News: models.py (Post: draft, scheduled, live, ended), services.py (the JSON card,
                   the Atom feed, the ETag, publish and withdraw - audited)
  verify/          UltraVerify: models.py (Organisation, Case, Proof, Representative, Invitation, Letter, Call, Evidence,
                   Message, PhoneCode, Mark, Disclosure), services.py (every rule: the three questions, who decides, what ends when), people.py
                   (a person's number, the mark, taking a proof back), told.py (what a service is told, and the record of it),
                   show.py (the code somebody shows), constants.py (the kinds,
                   the days), seal.py (what is kept sealed), names.py (the same name, and one easily taken for it), db.py (a
                   database of its own), methods/ (letter, call, person, picture, phone, document, vies, domain), urls.py,
                   management/commands/verify.py (maintain, check, vat, domain)
  storage/         cloud storage: models.py (StoragePlan, StoragePurchase; AccountStorage; StoredItem, StoredContent; SharedFile; StorageHoster, HosterPrice, StorageDay), services.py (the
                   variables, an account's limit, buying, what follows a payment), files.py (the tree, uploads, the limit
                   held, what is deleted), sharing.py (a file for somebody without an account), accounts.py (who keeps how much, one account's amount, a stopped one), hosters.py (who keeps the files for the store, their prices, what was kept each day), economics.py (what it earns and costs over a range), objects.py (the bucket: signed links and requests of the S3 API)
  feedback/        UltraFeedback: models.py (Product, Item, Entry, Vote, Follow, Seen, Attachment, Reply, Preference),
                   services.py (the board's rules), conversations.py (Help: a question to the team), mailboxes.py (support@ and the others read), constants.py (kinds, statuses, the seed
                   lists), mail.py, management/commands/feedback.py (maintain),
                   products.json, reply_texts.json, mail_texts.json
  web/             the pages: storefront.py, account.py, console.py, operator.py, pay.py, promote.py, direct_ads.py (the form of a
                   direct ad, the places and prices, Ads to confirm), take_part.py (the invitations to publish and to
                   advertise), news.py, reviews.py (an app's reviews), storage.py, storage_accounts.py, forms.py,
                   seo.py (what a search engine reads: canonical links, noindex, structured data),
                   verify.py, operator_verify.py, verification.py, verify_forms.py, verify_mark.py (UltraVerify: the applicant's and
                   the public pages, the verifiers', a publisher's, the forms, {% verified_mark %}),
                   help.py (/help/), operator_staff.py (the Staff page, invitations, an operator's own page),
                   ui.py (a form's field with Bootstrap's classes), pictures.py ({% picture %}, {% zoom %})
  texts.py         a text message, of UltraVerify's and of the affiliate programme's
  waiting.py       what waits for the operator, for the pages and the team's application
  desk/            what the team decides, for its application: sheets.py (lists, pages, blocks, acts), store.py, programmes.py,
                   money.py, checks.py (UltraVerify's), audit.py, texts.py (every word the application has in its languages)
  api/             the JSON service: views.py (the catalog, the apps), billing.py (the checkout), promote.py (advertising),
                   affiliates.py (the UltraAffiliates application), parcels.py (the buyer's parcels) and purchases.py (their purchases, with the licences),
                   both for the UltraStore application,
                   recovery.py (the account's: the recovery keys), feedback.py (the feedback board, under /feedback/),
                   operators.py (the team's applications signing in, and what waits), support.py (helping people), desk.py (what the team decides), news.py (ULTRA OS News, under /news/), storage.py (cloud storage), verify.py (UltraVerify: the keys, a confirmed organisation, and the UltraVerify application), storage_admin.py (what it earns and costs, for UltraCloud Admin)
  templates/       the pages; console/_*.html are the parts a page draws again in place
  static/portal/   portal.css (the look of Docs/UltraStore/design/README.md, on Bootstrap),
                   portal.js (dependent fields, forms sent in place, uploads), vendor/ (Bootstrap, Dropzone)
tests/             the portal end to end, through its pages and its JSON service
deploy/            the environment file, the systemd units and timers, the nginx server;
                   ultrasite-nginx.conf, a second store built with UltraSite beside these pages (Docs/UltraStoreAdmin/README.md, *A site of its own*)
```

## What comes next

In the order the store needs it:

1. **The run in Stripe's test mode** - one purchase, one renewal, one
   refund, one cancelled subscription (*Payment providers*, the last
   paragraph).
2. **Tax and payouts, what is left of them.** VAT by the buyer's country,
   invoices and credit notes, a quarter's figures and the publishers'
   payouts are built (*Buying*, 0.9.0). Left: a business buyer's VAT id and
   the reverse charge, the evidence of a buyer's country beyond what they
   said, the taxes of countries outside the EU, the payment provider's fee
   in the split, paying a publisher's payout through the provider's
   interface, and the self-billed document a payout is to a publisher -
   both built for the affiliates' payouts (*Affiliates*, 0.15.0), to be
   carried over.
3. **Buyer accounts** - built: the sign-in from the native store
   (2026-12-15), and the purchases with their licences on every machine a
   person signs in on (*A person's purchases*, 0.31.0). What is left is
   devices: a licence is not counted by the machines it is on, and a
   person sees no list of them.
4. **Review of listing changes.** Today an edit to a public listing, an
   app's or a product's, is live at once; an app's releases, a product's
   first appearance and the card of a product's advertisement are looked at.
5. **Advertising, its next steps**: the web store showing advertisements;
   whether an unused balance is paid back, and the policy saying so; the
   policy read by a lawyer; the rest of the console - ad groups, banners in
   other shapes, fixed slots. Paying into a balance and invoices wait for
   step 2.
6. **The shops, their next steps** (*The shops*): the native store and
   `UltraAccountCore` reading `/v1/products`; a buyer's library on the
   account (what was bought across the shops); streaming by subscription
   for music and video; the reading place across machines; other sellers'
   offers of one item and questions and answers on the marketplace.
7. **The provider, proven**: the OpenID Foundation's conformance suite and
   an outside review before a service that is not ours is registered;
   back-channel logout. A recovery code by text message, once the account has a verified phone number; a
   subscription on the account for the paid services beside cloud storage.
8. **The operator's work, what is left**
   ([the design](../../Docs/Research/UltraAdminDesignProposal.md)):
   UltraAdminAnalytics for the figures and the plans, and the questions people
   ask in ChatCube.
9. **More people per publisher** - the membership table has the roles
   (Owner, Developer, and advertising's Marketing, Billing, Analyst, which
   the pages hold to), the console has no page to invite anyone.
10. **Automatic checks on a build**: a malware scan and a smoke run; today
   the reviewer downloads the build and checks by hand.
11. **Translations** of listings (the catalog carries a text per language;
   the portal stores the one the publisher wrote) and of the portal's own
   pages.
12. **Cloud storage, what is left** (*Cloud storage*): the run against the
   real bucket (`ultrastore-portal storage check`); files of 5 GB and more,
   links to share a file in a browser - with a way for whoever opens one to
   report it - and a page for a person's files.
13. **UltraVerify, its next phases** (*UltraVerify*): a person's identity and
   age for everybody, the application, the affiliates moved over; then
   schools and universities vouching for their own people; then children and
   their guardians; then the state's identity wallet.
14. Discount and affiliate codes (a `code` sent with a checkout is kept on
   the order and takes nothing off), strikes and notices to publishers, a
   hash chain over the audit log, statistics for publishers.
