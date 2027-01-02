#### 2027-01-02 *0.1.62*
- **Get help on a purchase.** Each purchase on the account's page has the button, which opens UltraFeedback with the purchase already chosen; without
  UltraFeedback on the machine it opens the purchase's own page, which has the same.
- **Every limit of the portal counts the same whichever worker process
  answers.** Orders, reports, reviews, quotes, affiliate links, codes and
  texts, uploads, shared files, recovery keys, advertisement events: each
  was "so many in an hour for one address", counted in the memory of the
  worker process that happened to answer - so, in practice, as many times
  the limit as there were workers. They are counted in the database now, as
  the sign-in and the sign-up already were, and the limit is the number it
  says. The wrong secrets of a service at the sign-in service and the burst
  of clicks on one advertisement moved with them.
- What is refused leaves nothing behind: a flood writes at most as many rows
  for an address as its limit allows in the window.
- A try that the API refuses stays counted. A refused request writes
  nothing, which took its count away too; it is counted again after.
- **Several people can run the store, each with their part** (`Server/UltraStorePortal` 0.37.0, its README's *The operator's staff*). An operator has one or
  more of nine roles - new are *moderator*, *programmes*, *finance* and *analyst* - and each opens only its parts; before, every operator read everything.
  **After the update: `migrate`. Operators keep their role, but every operator now needs two-factor sign-in within 14 days**
  (`ULTRASTORE_PORTAL_OPERATOR_TWO_FACTOR_DAYS`): then neither the operator's pages nor the team's applications open without it.
  - An admin invites operators by mail and changes their roles on the new *Staff* page; the admin site is not needed for it any more.
  - Who has the role *support* gives back up to 50 euros on one order alone (`ULTRASTORE_PORTAL_SUPPORT_REFUND_LIMIT`); above it somebody with the role
    *finance* or *admin* decides.
  - A lost second factor is taken off by two operators, and only 72 hours after the person was told, who can stop it.
- **People ask the team for help, and get one conversation with an answer.** On the new page `/help/`, from UltraFeedback, or from *Get help* on a purchase, a
  suspended app or stopped storage. Who cannot sign in, or has no account, proves their email address with a link. Two years after it was solved, or after
  the last word in it, the words are removed (`ULTRASTORE_PORTAL_HELP_KEEP_DAYS`).
- **An account's storage is opened with its exact address and a reason**, which the audit log keeps; the list of who stores how much is for admins and auditors.
- A refund whose answer was lost on the way is not made a second time.
- **The team finds a conversation by any word in it**, its answers and notes included, and by a short word alone (*VM*). UltraFeedback Admin, which
  UltraAdminSupport replaces, is marked as retired in the list of apps.
- **Two figures are kept by the day from now on**: when a subscription stopped being renewed and by whom, and how often an app was downloaded on the store's
  pages.
- **UltraVerify, its first phase: who is behind a publisher is checked** (`Server/UltraStorePortal` 0.35.0, its README's *UltraVerify*). A company, a sole
  trader, an association, a school, a university or a public authority is confirmed when three questions are answered: does it exist, is it really them, may
  this person act for it. **Off until `ULTRASTORE_PORTAL_VERIFY=1`**; until then nothing of the store is different. After the update: `migrate`.
  - The operator's staff look up the official entry, print a letter with a code to the address *in that entry*, and meet the person in a video call. A VAT id
    is looked up at the EU's VIES and a website is proven by a file on it. A university and an authority need two operators; a refusal has a reason and is
    answered once.
  - A new operator role, `verifier`, decides and is the only one that opens what is sealed: names, birthdays, papers and the notes about people. It needs
    two-factor sign-in, and an admin does not have it. No number and no picture of an identity document is kept.
  - A confirmed organisation has a public page and a mark, on its publisher's pages and in the shops, and an answer at `GET /v1/verify/organisations/<id>`.
  - With it on, a new publisher is approved once it is verified. Those there before have six months; after that their new apps and products wait, and what is
    on sale stays on sale.
- **The shops' *Verified* badge meant only that something was typed into the VAT id field.** With UltraVerify on, the mark of a real check takes its place.
- **UltraVerify, its second phase: people** (`Server/UltraStorePortal` 0.36.0, its README's *UltraVerify*). Anybody from 16 on can have checked who they are
  and how old, in a video call or with a picture of their document. **Still off until `ULTRASTORE_PORTAL_VERIFY=1`.** After the update: `migrate`, and
  `migrate --database verify` where UltraVerify has a database of its own; and the two new parts of `deploy/nginx.conf`, for the papers under the store's address
  and for the page that checks a code.
  - The picture is prepared on the person's device: what it is for and the date across it, its number covered. It is encrypted as it arrives and gone with
    the decision, after 14 days at the latest; the daily job looks for one that is left and fails when it finds one.
  - Our services can ask at the sign-in whether somebody is 16 or 18 or older, for their checked name and for the organisations they act for. The person
    says yes first, sees who was told what and can end it. **A service never learns a "no"**, nor that somebody is too young.
  - One statement can be shown as a QR code that is good for five minutes and checked without a network.
  - An adult who wants it has *Identity checked* beside their name under reviews, as long as the account shows the name that was checked.
  - A telephone number is proven with a code by text; the number itself is not kept.
  - The new application [UltraVerify](../UltraVerify/README.md) does all of this in a window; its calls are under `/v1/verify/`.
- **Affiliates are checked by UltraVerify where it is on.** The programme learns whether somebody was met and is an adult, not their name or birthday; what it
  had written down of a document itself is moved there and deleted. Affiliates who were there before are asked to be met within six months, and nothing of theirs stops for it.

#### 2027-01-02 *0.1.61*
- **A lost connection is explained in the system's language** - while the
  catalogue, a picture or a download is fetched and while paying, no longer in
  the network library's English.

#### 2027-01-01 *0.1.60*
- **Making an account, the confirmation link again and a new password have
  limits that hold, and a price for asking often (UltraShield).** The three
  pages take an address from anybody and mail it; each was limited to a few
  an hour for one address and one of the portal's worker processes - nine in
  practice, none from the next address, and nothing against mailing one
  person all day or filling the table with accounts. They are now counted in
  the database, the same for every worker:
  - five mails a day to one address, whichever page and whoever asks;
  - a network's first five requests of an hour are free, so a person who
    makes an account notices nothing;
  - after that each costs the browser a computing puzzle - the one ChatCube's
    relay asks before it makes an ID - a tenth of a second to start and double
    the work each time the network's requests double. The page's script asks
    for it, solves it and sends the form; a browser without scripts is told
    that it needs them, and only then;
  - sixty requests an hour for one network at most.
  It is a price, not proof of a person. Adds migration
  `accounts.0004_counted`, `POST /account/shield/`, and request limits for
  these pages in `deploy/nginx.conf`.
- **Signing in is counted in the database too, and guessing at one account
  from many places costs something.** The ten tries in a quarter of an hour
  were for one address and one worker process; they are for the network now,
  and the same for every worker. An account that has had five wrong passwords
  in an hour - from anywhere - costs every further try the puzzle, harder as
  the wrong ones go on. It is never locked: a stranger's guesses cannot keep
  the owner out, whose browser computes for a moment. A network that gets
  twenty passwords wrong in an hour, whichever accounts, pays the same, and
  at two hundred waits for the hour. The second step of a sign-in and the
  sign-in of the team's applications are counted the same way; the latter's
  limit had only held because the old counter was not undone with a refused
  request.
- **An affiliate's phone code has limits that hold.** Every text is the
  operator's money, and the only limit was three an hour for one address and
  one of the portal's worker processes - nine in practice, and none at all
  from the next address. The texts that went out are now written down and
  counted in the database: three in a day to one number whichever profile
  asks, ten in thirty days for one profile, and 100 in 24 hours all together
  (`TEXTS_PER_DAY`), past which the store sends none, writes it into the audit
  log and mails `TEXTS_ALERT_EMAIL` once a day. A text the gateway did not
  take is not counted. `POST /v1/affiliates/me/phone` answers `429` when a
  limit is used up. Adds migration `affiliates.0007_texts_sent`.
- **The pass a ChatCube relay takes for a paid plan** (`POST
  /v1/chatcube/plan-pass`). A ChatCube relay texts the code that confirms a
  phone number only for a ChatCube ID whose owner pays for a plan - every SMS
  is its operator's money - and it knows no accounts. The account says it: a
  token signed with the key of the identity tokens, good for ten minutes,
  naming the ChatCube ID the account vouches for, the last paid day, and the
  account under a name of its own for the relays (not its number, and not
  what any other service is told). The relay checks it against `/oauth/jwks`
  alone; the portal keeps nothing. An account that pays for nothing is
  answered `402 plan_required` with the page where it can.

#### 2026-12-31 *0.1.59*
- **The portal's catalog says how high each picture is** (`height` in `icon_variants` and `screenshot_variants`), so a page made from it keeps the picture's place
  while it loads.
- **A release in the catalog says the moment it came out** (`published`) beside its day, so the newer of two of one day is known; the portal writes it.

#### 2026-12-31 *0.1.58*
- **An app has ratings and reviews** (`Server/UltraStorePortal` 0.34.0, its README's *Ratings and reviews*). A signed-in person gives an app one to five
  stars and, if they like, a line and a text, once for each app, and changes or deletes them later. The app's page shows the average, how many gave how many
  stars and the most helpful reviews; `/apps/<id>/reviews/` has all of them; the cards show the stars, and a list sorts by *Best rated*. While nobody has
  rated an app its page asks for the first review.
  - An app only for buyers is reviewed by who paid for it, and a buyer is marked; the publisher and the store's staff do not review.
  - The publisher answers in the console (*Reviews*); anybody reports a review; the operator takes one off the page with a reason its writer reads, and puts it
    back. The figures are counted from the reviews and typed nowhere.
  - The signed catalog carries an app's `rating` (average, count), brought up to date once a day by `ultrastore-portal reviews maintain`, a part of the daily
    timer. **After the update: `migrate`**, as with every one.
- **The desktop store shows an app's stars** on its card and on its page, with *Reviews* leading to the marketplace's page (`Catalog.h` 0.10.0: `Rating`). A
  rating in a catalog that is none is ignored and the app stays.
- **The portal tells search engines what its pages are** (`web/seo.py`, the README's *What a search engine reads*). The store's pages were titled *ULTRA OS*
  and had no canonical link, searches and filtered lists were indexed as pages of their own, and the sitemap left out the categories, the shops, the products
  and the news.
  - The store's pages are *UltraStore* in the title and have a description each; every public page names its one address; searches, filtered and empty lists,
    unlisted apps and the pages of an account carry `noindex`.
  - `/sitemap.xml` lists everything that is public, each with the day it last changed.
  - An app's page says what it is as structured data - name, category under Google's name for it, systems, version, price, publisher - and its rating and
    reviews when it has some. None is claimed for an app nobody reviewed.

#### 2026-12-30 *0.1.57*
- **The operator sees who uses how much cloud storage** (portal 0.32.0), on
  `/operator/storage/accounts/`: every account with what it keeps and what it
  may keep, the largest first, and lists of those that are nearly full, over
  their limit or stopped. Names of files are not shown.
- **One account can get an amount of its own**, more or less than everybody
  has free, for good or until a day. What somebody pays for is not taken away.
- **An account can be stopped from storing anything new.** Its files stay and
  can be fetched, moved and deleted; the person gets the reason by mail, on the
  storage page and in the application that wanted to store a file.
  The mail and the page name support@ultraos.eu for questions
  (`ULTRASTORE_PORTAL_SUPPORT_EMAIL`).
- Every such change needs a reason and stands in the audit log.
- **The cloud storage has its first offers**: Mini 20 GB for 0.99 EUR a month,
  Basic 100 GB for 2.49, Plus 500 GB for 9.99, Premium 1 TB for 19.99,
  Business 2 TB for 35.99 and Business Pro 10 TB for 179.99, beside the
  5 GB everybody has. They show once a storage is connected; a size a portal
  already offered keeps its price.
- **An offer has a name**, on the storage page, in the order, on the invoice
  and in `GET /v1/storage/plans`; the operator sets it with the prices.
- **What the cloud storage earns and what it costs** (portal 0.32.0): for any
  range of days the portal reckons the income, the VAT in it, refunds, the
  payment provider's part, the cost of every storage hoster and the result,
  and holds them against the range before. The team sees it in the new
  application UltraCloud Admin.
- **Hosters and their prices are kept with the day they begin**, so the past
  keeps the price it had. Cloudflare R2's Standard prices are there from the
  start, with the higher storage price of 2027.
- **How much the bucket holds is written down once a day**, and the requests
  to it are counted: that is what the cost is reckoned from.
- **Storage plans have a first and a last day** (portal 0.33.0), so a new
  price is prepared before its day: the plan there is ends, and one of the
  same size begins on the next day. On one day a size is sold once.
- **The team makes, changes, ends and deletes the plans in UltraCloud
  Admin**, as on the operator's page: the name, the size, the price a month
  and a year, the days, whether it is offered - and the free storage, the
  currency and ChatCube's file sizes. Whoever has a plan keeps what was
  bought; a plan somebody bought cannot be deleted.

#### 2026-12-29 *0.1.56*
- **What you buy follows you to your other machines.** Signed in, the store
  fetches the licences of the apps your account bought, checks them and
  keeps them as if they had been bought on the machine: they renew, download
  and can be cancelled there.
- **Your purchases** on the account's page: everything the account bought,
  on any machine and in every shop, what became of it since, and the
  purchase's own page with the receipt.
- **Add to your account** puts what was bought on this machine without
  signing in onto the account. It is a button, not automatic: the purchase
  may be somebody else's.
- `UltraStore account` works with the UltraAccount: `signin` (in the
  browser), `signout`, `me`, `purchases`, `sync`, `add`.
- Removed: the sign-in and account pages of the earlier account service, the
  *Account service* setting and the catalog's `account_url`. That service
  has been gone since 2026-12-02; its leftover session file is deleted when
  the store opens.

#### 2026-12-28 *0.1.55*
- **Affiliates earn 30 % on ULTRA OS software and 10 % on ULTRA OS hardware**
  (portal 0.30.0), on every sale; everything else stays at 5 % and whatever
  its publisher adds. The 5 % come out of the store's fee as before, the rest
  out of the ULTRA OS Project's own proceeds. The rates and the publishers
  they are for are settings.
- **Hardware can be advertised.** The affiliates' product list has the paid
  products of every shop now, not the apps alone, and a purchase through the
  marketplace's basket earns the affiliate whose link led to it: the basket
  dropped the link until now. Delivery charges are not part of a commission.
- **The affiliate programme has an application of its own**, UltraAffiliates,
  signed in with the UltraAccount. The portal answers it under
  `/v1/affiliates/` with the new scope `affiliate`.
- **Whoever changes where their money goes is mailed, and payouts wait**: a
  publisher's owner and an affiliate alike, for the bank details and the
  Skrill address, wherever they were changed. The mail goes to the account's
  own address, shows the old and the new details with all but the last four
  digits hidden, and says what to do if it was somebody else. For seven days
  (`ULTRASTORE_PORTAL_PAYOUT_DETAILS_HOLD_DAYS`) no payout is made to the new
  details; one that was due in them is made up by the daily maintenance. The
  operator's payout pages list who waits, and
  a payout that was made without details is not marked paid before the days
  are over. The change is in the audit log.
- **Erasing an account takes the affiliate's Skrill address with it.** The
  bank details went already, the address stayed in the emptied profile.
- **Timers, ready to be switched on** (`Server/UltraStorePortal/deploy/`):
  `ultrastore-portal-daily.timer` starts the new `ultrastore-portal maintain`,
  every module's daily work in one run - commissions approved, payouts that
  waited made up, recurring payments ended, accounts erased, uploads and old
  rows tidied up - and `ultrastore-portal-payouts.timer` makes last month's
  payouts out on the first (`maintain --monthly`). A part that fails keeps no
  other from running. The operator's first page says when nothing has run for
  two days, and what failed. Timers of one's own for the single commands are
  to be switched off for these.
- **A commission on hardware is approved 30 days after its delivery**, no
  longer after the payment: a parcel that comes late can still be sent back
  when the old 30 days were over. The affiliate reads *waiting for delivery*
  until the seller marks it delivered; one that was sent and is never marked
  delivered counts as delivered 30 days after it was sent
  (`ULTRASTORE_PORTAL_DELIVERY_ASSUMED_DAYS`), and a return that is asked
  for has 30 days before the commission is approved. Software counts from the
  payment as before.
- **A seller's share of goods is paid out by the same rule**: 30 days after
  the delivery, no longer after the payment, so nobody is paid for a parcel
  that is still under way. *Sales* in the developer console says which share
  waits for a delivery, and *Deliveries* what marking a parcel starts. What is
  given back of goods whose share was not paid out yet waits with that share
  and no longer comes off what other sales brought. Apps, media and trade
  offers count from the payment as before.
- **What was never marked sent is never paid out**, neither the seller's
  share nor an affiliate's commission: nobody is paid for goods they did not
  ship. *Sales* says *not marked sent* beside such a share, *Deliveries* that
  it is not paid out, and a seller who forgot is paid once they mark it.
  Goods refunded before they were sent are settled with the refund.
- **A seller can give a tracking link** with the carrier and the number, when
  they mark a parcel sent or later, and change or remove it while the parcel
  is on its way. The buyer's order page has *Follow the parcel* and says which
  site the link leads to; only https addresses are taken.
- **The buyer is told how far the parcel is**: a mail when it is sent, when a
  tracking link comes or changes, when it was delivered and when a return is
  refunded, each with the link and the page of the purchase.
- **The UltraStore application shows it too.** Signed in, *Your parcels* on
  the account's page lists what was bought and how far it is, with *Follow
  the parcel* and *Your purchase*; what is new is marked, and the number of
  news stands beside the name in the header. Whoever is signed in from before
  signs in once more to allow it.
- **Sellers get a mail when goods are sold**: what was bought, for how much and
  the page to send it from, one mail for everything of theirs in a basket. It
  goes to the shop's support address, its owner and its developers.
- **Sellers are reminded of parcels they did not mark as sent**, three days
  after the payment and then every week, in one mail for all of them. A
  product that promises a longer delivery gets that time first; the store sets
  the days or switches the reminder off.
- **Goods can be bought again**: whoever had bought one while signed in read
  *You own this. The file is on your order page* and could not buy another.
- **Deliveries lists first what waits for the seller**: goods asked to be
  taken back, then parcels to send, then those on their way.
- **Signing in once more in UltraStore goes to the account the person is
  signed in at**, no longer always to the built-in address.
- **Goods bought without the basket are on the Deliveries page** as well,
  so they can be marked sent; those sold before the update are added.
- **A parcel whose money went back before it was sent cannot be marked sent**
  any more; the seller reads *Refunded: do not send it*.
- **A parcel is marked sent and delivered once.** A second *Delivered* moved
  the day, and with it the buyer's days to send the goods back.

#### 2026-12-28 *0.1.54*
- **The store portal texts an affiliate's code through BudgetSMS** (portal
  0.29.0). The operator sets the account in
  `ULTRASTORE_PORTAL_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`; `_FROM` is
  the sender the text shows (`UltraStore`). They take the place of
  `ULTRASTORE_PORTAL_TEXT_GATEWAY_URL` and `_TOKEN`, which are not read any
  more. A text BudgetSMS refused says so on the affiliate's page, and the
  reason is in the portal's log.

#### 2026-12-28 *0.1.53*
- **UltraStore shows advertisements.** *Sponsored* tiles on Discover, in a
  search's results, in a category's list and at the foot of an app's page: an
  app by its own card, a direct ad by a picture, a headline and the website it
  leads to. Each is marked, *Why this ad?* says who pays and why it is there,
  and *Hide this ad* puts it away for good - remembered on your machine, the
  store is not told. What is shown is chosen from the page alone, asked
  without saying who asks. An app you have already is not advertised to you.
- **The portal's `POST /v1/promote/decide` takes `skip`**, the apps a short
  list on the page shows already, so that the place goes to another one.
- **Every shop invites to publish in it, and to advertise in it** (portal
  0.26.0). Two offers, kept apart. *Publish or sell here* is a dashed card in
  the shop's colour and in its own words - *Publish your app*, *Sell your
  products*, *Release your music* - at the end of a list and at the foot of the
  front page. *Advertise with UltraAds* is there while advertising is switched
  on: *Your ad here* where a place in a front page's Sponsored row is not
  taken, a line under a list with the least a click costs, and a panel at the
  foot of the front page.
- **Direct ads: somebody without a shop advertises.** An own picture, headline,
  text and link - to any website - for the front pages and the lists of the
  shops one ticks, never among search results. The operator looks at each one
  under *Ads to confirm* and confirms it, asks for a change or refuses it;
  confirmed, it appears by itself from its first day while there is a balance.
  A new picture, text or address waits again.
- **The operator opens the shops' places for advertisements** on the
  Advertising page, a whole shop at once or one by one; until now the pages
  offered no way to. A game's advertisement appears in the games shop as well.
- An advertisement's *Not this one again* reads *Hide this ad*, and an app's
  icon no longer stands away from the edge of its card.
- **A new product is looked at once** (portal 0.27.0). A merchant sends a new
  product to the store; the operator sees on the review queue what a buyer
  would see and releases it, or asks for a change with a reason. Released, it
  is its merchant's: edits, *Take down* and *Publish* need no second look. The
  switch *Look at new products first* on the review queue turns this off. What
  is in a shop today stays there.
- **The advertisement of a product waits for the operator too**, under *Ads to
  confirm* beside the direct ads. A new name, summary, cover or maker waits
  again; the price does not. An app's advertisement needs no second look, its
  releases are reviewed.
- **An advertising policy is prepared**, and the operator reads, changes and
  puts it in force at *Advertising*, *Policy*. Until then the review queue says
  that none is in force. From then on nobody advertises without accepting it.
- **The portal tells the team's applications what waits**
  (`GET /v1/operators/waiting`): ads, releases of apps, products, publishers,
  affiliates and reports. UltraStoreAdmin warns from it.

#### 2026-12-28 *0.1.52*
- **The cloud storage hands a file to somebody without an account** (portal
  0.25.0), for ChatCube's large files. ChatCube encrypts the file before it
  stores it; the receiver's ChatCube fetches it with a word from the message.
  It is a request between programs, not a link for a browser, and it ends when
  the file or the account is deleted.
- **How large such a file may be is the operator's to set**, on
  `/operator/storage/`: 2 GB with a paid storage plan, none without one, until
  it is changed. The storage page names it with the offers.
- **A file that was reported can be stopped** by administrators and support:
  nobody fetches it any more, and its account cannot share it again.

#### 2026-12-25 *0.1.51*
- **On Linux an installed app is in the application menu**, with its icon, and is
  offered under *Open with* for the files it reads. Apps installed before get
  their entry when the store next refreshes its catalog. Removing an app takes
  its entry out; an entry you changed or deleted yourself is left that way.

#### 2026-12-24 *0.1.50*
- **The cloud storage keeps files** (portal 0.24.0). An account's folders and
  files are held in an object storage behind the store - Cloudflare R2 first,
  or any other with the S3 API, by changing the settings - and an application
  stores and fetches them through links for one file each. The storage's own
  key never leaves the server.
- **The amount an account has is binding**: a file that does not fit is refused
  before it is sent, uploads on their way count, and nothing is deleted when an
  amount runs out. The storage page and the account's page say how much is
  used, and the page for closing an account says that its files go with it.
- **Nothing is sold before there is a storage**: the offers show once one is
  connected and `ultrastore-portal storage check` can be asked whether it does
  what it must.

#### 2026-12-24 *0.1.49*
- **The store can change its payment service.** It sells through Stripe now;
  Skrill stays available, and a subscription bought through the one before
  goes on where it began. Buyers see the same steps: the payment page opens in
  the browser, and the app is yours as soon as the payment is confirmed.
- **Whoever gets a subscription refunded is not charged again.** A full refund
  took the licence back and left the recurring payment running at the payment
  service. Now both end together; if the payment service does not answer, it
  is asked again every day until it has ended the payment. Subscriptions
  refunded before this update are ended too.
- **Money the store is not owed goes back by itself:** an order paid twice, or
  a renewal charged after the subscription was refunded.
- **Disputing a payment at your bank stops further charges**, and a refund
  made on the payment service's own pages shows up in the order.

#### 2026-12-24 *0.1.48*
- **The store portal sells cloud storage** (portal 0.22.0). The operator sets
  how much every account has free and offers larger amounts for a price a
  month, a price a year, or both (`/operator/storage/`); an account buys one on
  `/storage/` as a subscription, with the receipt, the tax invoice and the
  renewals of any other purchase. A running subscription keeps its amount and
  its price; buying another amount ends the renewal of the one before; an
  account cannot be closed while its storage is renewed. No page and no offer
  is shown until the operator adds the first one.
- `GET /v1/storage` tells an application how much the signed-in account may
  keep, `GET /v1/storage/plans` what is free and what can be bought. The
  service that keeps the files is not connected yet
  (`Server/UltraStorePortal/README.md`, *Cloud storage*).

#### 2026-12-18 *0.1.47*
- **A way back.** The header starts with a back arrow, as a browser's: it
  shows the page before - the section, the app page, the screenshot - and
  is greyed out when there is none. Alt+Left and the mouse's back button do
  the same. Before, an app page had only its breadcrumb, and nothing led
  back from one section to the last.
- **The tiles fill a wide window with more columns, not wider tiles.** The
  rows of *New and updated* were two columns at any width, each stretched
  across half the window; they now wrap like the cards, as many to a line
  as fit, and grow only up to a reading width. The cards grow with the
  room up to a most as well, so a line of them ends at the window's edge.
- **Screenshots at full size.** A screenshot on the app page opens in the
  window at its size: the wheel zooms, a drag pans, a double-click fits it
  again; the arrows (and the Left and Right keys) step to the previous and
  the next, and *Back to the app* or Escape returns.
- **The featured app says what it is.** The hero on Discover has its
  description in the middle now, on a white card between the text and the
  screenshot: *About this app*, the first three lines or so (cut at a
  word), and *Read more* for the app page. In a window too narrow for three
  columns the card goes under the text and the screenshot, full width.
- **The program is `UltraStore`, as every ULTRA OS app is named after
  itself.** It was `ultrastore` (`ultrastore.exe`, `ultrastore.com`); now
  `UltraStore`, `UltraStore.exe` and `UltraStore.com` beside it for a
  prompt. The shortcut starts `UltraStore`, the help and `--version` say
  `UltraStore`, and the commands are `UltraStore install …`,
  `UltraStore installed` and so on. The `ultrastore://` links keep their
  lower-case scheme. A script that called `ultrastore` on Linux calls
  `UltraStore` now; on Windows and macOS either spelling finds it.

#### 2026-12-16 *0.1.46*
- **The texts of signing in with the ULTRA OS account are translated.** The
  30 texts that came with the browser sign-in (the sign-in and sign-up
  notes, "Manage your account", what the account does in the store) showed
  in English in every other language; they are translated in all 30.

#### 2026-12-16 *0.1.45*
- **Sign in is back, with the ULTRA OS account.** The header had no *Sign
  in*: the pill showed only when the catalog named an account service, and
  the service it meant was removed on 2026-12-02, so the store's catalog
  names none. The pill is now always there and signs in with the
  UltraAccount - the UltraStore portal's account, the one UltraAccount and
  UltraFeedback use. *Sign in with the browser* or *Create an account*
  opens the account's own page in the browser; the password is typed there
  and never into the store, and the store goes on by itself once the person
  has allowed it (*Open the page again* and *Cancel* while it waits). The
  sign-in is the machine's: a person signed in with UltraAccount is signed
  in to the store too, and *Sign out* signs every ULTRA OS application on
  the machine out. Signed in, the pill shows the initials and the name and
  opens the account page: the name, the address, *Manage your account*
  (the account's page in the browser) and *Sign out*.
- **An app bought while signed in is recorded on the account**: the
  checkout carries the account's access token, which the portal reads to
  know the buyer. The token goes only to a payment service that is the
  account's own installation - the same host, or `store.<domain>` beside
  `account.<domain>`, over https - because it signs in as the person; a
  store on another operator's catalog gets none. The licence stays on the
  machine it was bought on, as before: the account does not bring it to
  another machine yet, and the store does not list a person's purchases -
  the portal has no service for either.
- The sign-in and account pages of the earlier account service are shown
  instead when the settings or the catalog name such a service.
- The new texts are in English in every language until the next
  translation pass.
- **The text was a third too large, and followed no font setting.** The shop
  design is drawn in CSS pixels - a 14 px body, 13 px captions, a 36 px
  title - and those numbers were handed to the text engine as points, so
  every text came out a third larger than drawn (14 pt is 18.7 px), half as
  large again as the fields, the dropdowns and the downloads strip in the
  same window, which take their size from the theme. The desktop's font
  size, its text scale and `Appearance.conf`'s `fontsize` and `scale`
  changed nothing. The design's body is now the theme's `Body` - the size
  of every field and menu on the machine - and each other size keeps its
  proportion to it (`Theme::Pt`, `StoreTheme.h`), so the store's text is
  the size of the text around it (9 pt on a stock Windows, where it was
  14) and grows with the text scale. The body text is in the theme's
  interface font, as the fields beside it always were (it was Inter,
  whatever the desktop's font); headings, app names and the wordmark stay
  in Manrope.
- **The window keeps the design's proportions at any text size.** Its
  lengths were fixed pixels - 40 px pills, 300 px cards, a 240 px filter
  column - whatever the size of the text in them, so a large text scale
  clipped the filter checkboxes and the sort dropdown and a small desktop
  font left the page loose. Every length is now the design's pixels at the
  same unit as the text (`Theme::Unit`, `Theme::Px`): pills, cards, icons,
  pictures, paddings and gaps grow and shrink with the text. The first
  window opens at the design's size at that unit, never larger than the
  screen; the header has one more level for a narrow window at a large
  text (the section pills as wide as their texts), and the featured app's
  picture moves under its text when the two no longer fit side by side.
- A change of the desktop's font, its size or the text scale reaches the
  open window at once: the texts are set again and the window is built
  again at the new size, on the page that was open. A form's typed,
  unsaved text does not survive that rebuild.
- Web store: its texts are the design's sizes (they were a third larger
  too), and its search field is in Inter like the rest of the page - it
  named the theme's font, which the browser runtime does not carry. The
  page is the design pixel for pixel: a browser has no desktop text size,
  its zoom is the reader's scale.

#### 2026-12-16 *0.1.44*
- **45 texts that were English in every language are translated** - game
  genres, controller and player details, system requirements, the PEGI
  descriptors, the affiliate link's notes - in all 30 languages, each read
  a second time by an independent reader.

#### 2026-12-14 *0.1.43*
- Web store: the rows under *New and updated* get their number and their id from the same count. The number was raised and read in one call, so in what order was up to the compiler, and a row's id could be one off from its number.
- The web store (`Apps/UltraStore/web`) builds again: it named the colour constants (`Theme::kSurface`, `kAccent`, `kTextBody` ...) that the dark look turned into functions, so the WebAssembly runtime build (the `dynamic` variant) stopped compiling. A colour is now called where one is set and handed over uncalled where an element keeps it - texts, surfaces, the eyebrow and the badges, which take their fill and ink as functions.

#### 2026-12-13 *0.1.42*
- **A dark look.** Under a dark desktop, or with Settings > Display > Theme
  set to Dark, the store stayed light: a white window with white cards and
  dark text, next to a dark downloads panel and dark scrollbars. Its header,
  pages, the featured app, the cards and rows of apps, the app page, the
  category chips, the price filter, the search and code fields, the sign-in
  and account pages, the queued downloads and the status line now take the
  theme's colours under a dark look, the Refresh, Settings and link icons
  show in the text's colour, and the whole window changes at once when the
  look does. The light look is unchanged.
- The colours of the texts ("Free" in green, the grey captions) no longer
  turn to plain black after the Theme is changed in Settings, and "Nothing
  queued" on the downloads panel keeps its grey.

#### 2026-12-12 *0.1.41*
- **A theme of its own: System, Light or Dark.** Settings > Display > Theme. System follows the desktop, Light and Dark hold for UltraStore alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-05 *0.1.40*
- **The feedback board is part of the portal** (`Server/UltraStorePortal` 0.18.0, its README's *Feedback*). UltraFeedback's address has always been the store's - `https://store.ultraos.eu/feedback` - but behind it stood a service of its own (`Server/UltraFeedback`, FastAPI, its own database, settings, unit and nginx location) that asked the portal over HTTP whose token it had been handed. The portal answers `/feedback/` itself now, and that service is removed with its workflow.
  - **The same JSON service** under `/feedback/v1/…` (`api/feedback.py`): the products, the board, an item with its thread, the roadmap, a person's own items, votes, follows, what is unread, attachments, and the team's calls - so the UltraFeedback and UltraFeedback Admin applications speak to it as they are.
  - **A person is the portal's account.** The access token is looked up where it was issued, with no request to the account and nothing believed for five minutes: a sign-out or a closed account ends writing at once. An answer is mailed to the account's address as it is then; no copy of it is kept. The name beside a person's words is the one they gave the account, and never a part of the email address - an account without a name read as the address's first half before.
  - **The records are the portal's** (`feedback/`, Django models with a migration; MySQL, PostgreSQL and SQLite as for the rest): the product list follows `feedback/products.json` with every `migrate`, the standard replies are seeded once, the attachments are files under `DATA_DIR/feedback/`. The admin site lists the items and edits the products and replies.
  - **The mail is the portal's** (`ULTRASTORE_PORTAL_SMTP_URL`). Without a mail server nothing of the board is sent or printed, and a forward answers 503 `no_mail`.
  - **An erased account** leaves what it wrote as *Former user*, without its `contact` field.
  - **A request that is not what the service expects** - a body that is no JSON object, a text where a number belongs - answers 400 `bad_request` in the service's own `{"error", "error_description"}`, and a method an address does not have 405.
  - **To deploy**: `ultrastore-portal migrate`. The limits are `ULTRASTORE_PORTAL_FEEDBACK_MAX_ATTACHMENT_MB`, `_MAX_ATTACHMENTS`, `_ITEMS_PER_HOUR`, `_COMMENTS_PER_HOUR`; `ULTRASTORE_PORTAL_FEEDBACK_STAFF_TOKEN`, when set, is an admin with no person behind it, for a script. No `/feedback/` location is needed in nginx any more.
- **The operator's staff is the portal's** (`Server/UltraStorePortal` 0.19.0, its README's *The operator's staff*). An operator is a portal account, and three things were missing for the team to work there:
  - **Roles.** `admin`, `reviewer`, `support`, `auditor` on the account (`operator_role`; an operator with none named is an admin, as all were). Every operator reads every operator's page; a decision on a publisher or a release, the editor's picks and the publish are a reviewer's, the reports and an app's suspension are support's, money and the two programmes an admin's, and an auditor changes nothing. A page shows an operator the controls of their role and no other - a form the role may not send is not drawn, a line says so where a card would be left empty, and the sidebar names the role; a request sent all the same is sent back with a line saying so, and nothing is written.
  - **Two-factor sign-in**, for any account: an authenticator app (TOTP) and eight recovery codes, set up on the account's page (`/account/two-factor/`) with the secret as text and as a QR code. The sign-in page then asks for the code on a second page; nobody is signed in between the two, a code is taken once, a recovery code is used up. It holds wherever a password signs in - a service's sign-in request, a closed account coming back, and the admin site, whose own sign-in now leads to the account's.
  - **The team's applications sign in here**: `POST /v1/operators/signin` `{email, password, totp?, recovery_code?}` answers a session for an operator's account (`…/signout`, `…/me`). The session is a random token kept as its hash; it ends with its hours (`ULTRASTORE_PORTAL_OPERATOR_SESSION_HOURS`, 12), a sign-out, a new password, or the account no longer being an operator's, and the role is read from the account at every call. The feedback service takes it as the team's bearer; `ULTRASTORE_PORTAL_FEEDBACK_OPERATOR_SESSION_SECRET` is gone, and no secret is shared with another service.
  - **To deploy**: `ultrastore-portal migrate`; make the team's accounts operators with a role in `/admin/`.
- **The earlier services are removed from the repository**: the marketplace service (`Server/UltraStoreMarket`), the payment service (`Server/UltraStorePay`) and the database layer the two shared (`Server/UltraStoreDb`), with their workflows. The portal does what they did - it sells with the same protocol and licence, takes the reports, runs the review and the publish, and now keeps the operators - and none of them was in use. Of `ultrastore-db`, the one-time codes went into the portal (`accounts/totp.py`); the operator's signed session is replaced by the portal's own, and the database layer is not needed by a Django project. The tools that spoke to them are removed with them: the operator's window and command line (`Apps/UltraStoreOperator`, `ultrastoreop`, with its tests, documentation and translations) and the admin backend's `sale sync` and `market` commands. In this README *The operator tier* now says what the portal does, and the milestones say what was built and removed.

#### 2026-12-03 *0.1.39*
- **Several accounts on one browser, a chooser between them, and registering from an application** (`Server/UltraStorePortal` 0.17.0, its README's *Which account*; `Apps/UltraAccount` 0.2.1). *Create an account* in the UltraAccount application opened the sign-up page and nothing more: a browser that was signed in already was sent on to the store's console, and the application never heard of the new account.
  - **A browser can be signed in to several accounts.** Signing in as someone else where a person is signed in adds an account, where it ended the first one's sign-in before; the browser acts as the one that signed in last. An account waiting beside another is good only while its sign-in record is - a new password, a closed account or a service's sign-out end it - and a browser keeps five at most. *Sign out* ends them all.
  - **`/account/choose/`, the chooser**: go on as one of the accounts signed in here (no password - each gave its own in this browser), *Use another account* (the sign-in page), *Create an account* (the sign-up page), *Sign out of all accounts*. The profile page links to it; the consent page names the account and has *Use another account*.
  - **A service's sign-in goes by the chooser** with `prompt=select_account` - which meant the password again before - and, without being asked, once more than one account is signed in. `prompt=none` takes the account the browser acts as.
  - **`prompt=create`** (OpenID Connect's *Initiating User Registration*): the request starts at the sign-up page, the mailed link - opened in the browser that signed up - adds the new account beside whoever is signed in and leads back to the request. The sign-up page is shown to someone who is signed in, too, and the sign-in page's *Create an account* takes a waiting request along.
  - **A mailed link that cannot lead back says so.** The link of a sign-up a service's request started carries that service's name. Opened in the browser that registered, within half an hour, it goes on to the request; opened anywhere else - a phone, the mail program's browser - or later, it confirms the address and ends on a page that says one step is left: go back to the service and sign in there (for UltraAccount, *Sign in with the browser*) - where it ended in the store's console before, with the application none the wiser. The mail says which browser to open it in; the *Check your mail* page has *Sign in here to go on*; a link sent again names the same service.
  - The way back from each of these pages carries the account's signed note of when it sent the person there, so that opening it by hand leads to the same page again; where a person goes on is a path of the account's own host.
  - With two hosts the store keeps the sign-in it was given: its *Sign out* ends that account's sign-in, the account's ends every one.
  - Not in it: accounts remembered after signing out, a sign-out of one account from the chooser, the native store's own sign-in.

#### 2026-12-02 *0.1.38*
- **The account for the desktop: UltraAccount signs in through the portal, and the portal keeps the recovery keys** (`Server/UltraStorePortal` 0.16.0, its README's *Recovery keys*; `Apps/UltraAccount` 0.2.0, `Apps/UltraAuthenticator` 0.2.13). The UltraAccount application still asked the earlier account service (`POST /account/v1/signup`), which the portal replaced without keeping its interface, so creating an account answered 404.
  - **The `ultraaccount` client**, made by the migration (`identity` 0002): public, PKCE, the return address `http://127.0.0.1/callback`, the scopes `openid profile email offline_access recovery_keys`. The applications on a person's machine sign in with it in the browser - the consent page every time, as for every application on the person's own machine.
  - **Recovery keys**: the half of a key an application leaves with an account (UltraAuthenticator's forgotten master password), sealed with AES-256-GCM under `ULTRASTORE_PORTAL_ESCROW_KEY` and bound to its id and its account; `GET` / `POST /v1/me/recovery-keys` and `DELETE /v1/me/recovery-keys/<id>` for an access token with the new scope `recovery_keys`; `GET /v1/recovery-keys/<id>`, `…/code` and `…/release` for whoever holds the key's id - a six-digit code to the account's verified address, good for ten minutes and five tries, one a minute and five a day for an account. The person is told by mail when a key is added and when one is released; both are in the audit log. The profile page lists the keys with *Remove*; an erased account's keys are erased; `oidc cleanup` clears the codes that ran out. Without the escrow key the service answers 503 and keeps nothing.
  - **The discovery document names the account's pages** for the application: `ultraos_signup_page`, `ultraos_account_page`, `ultraos_account_api`.
  - **To deploy**: `ultrastore-portal migrate`, and `ULTRASTORE_PORTAL_ESCROW_KEY` (64 hex digits, `openssl rand -hex 32`; in every backup, never changed) in `/etc/ultrastore-portal.env`.
  - **The earlier account service is removed**: `Server/UltraStoreAccount` and its workflow (`.github/workflows/ultrastore-account.yml`). Nothing runs it and the portal has replaced it. What still expects it has nothing to speak to until it is moved to the portal's sign-in: the native store's *Sign in* (`Apps/UltraStore/core/Account.*`, shown only when a catalog names an `account_url`, which the portal's catalog does not) and the operator tool's *Users* page (`Apps/UltraStoreOperator`).
  - Not in it: a phone number on the account and the code by text message, a subscription on the account - both were the earlier service's and wait for the portal to have them.

#### 2026-12-01 *0.1.37*
- **UltraAffiliates, the rest of phase 3, and the first of phase 4** (`Server/UltraStorePortal` 0.15.0, its README's *Affiliates*; `Docs/Research/UltraAffiliatesDesignProposal.md` §8). What the design left after the holdback and the monthly payouts.
  - **The credit note comes with the payout**: a self-billed credit note, numbered in the store's invoice series, issued when the payout is made and shown on it (`/affiliate/payouts/<no>/document/`, to print or save as PDF). The payout is the remuneration before VAT: an affiliate with a VAT id of the seller's country has VAT added on top and the gross transferred; another EU country's id gets the reverse-charge note; no id, no VAT shown, and the note says so. Nothing while the seller's tax details are not configured.
  - **Skrill pays it** where the affiliate gave a Skrill address in their profile and the store's Skrill API is configured: *Pay through Skrill* on the payout's page sends the gross from the store's account (the Automated Payments Interface's send money, `billing/skrill.py` 0.2.0) and marks the payout paid with Skrill's transaction id; the payout's number is the reference, so nothing is paid twice.
  - **A ban is settled on the record**: every pending commission and what is still held back is forfeited; what was approved and owed is paid in a last payout whatever the minimum, or forfeited as well when the operator says so; the record says what was done. Once per ban.
  - **A merchant reports an affiliate** from `/console/affiliates/`; the operator sees the reports on `/operator/affiliates/`, decides on the affiliate's page and closes each with what was found, which the merchant reads.
  - **The affiliate's numbers** on `/affiliate/`: for 7, 30, 90 or 365 days the clicks, sales, new customers and earnings; the earnings by week over twelve weeks by source; the campaigns with clicks, sales, rate and earnings; what sold.
  - **A risk score**, written by the daily maintenance: points for a flood of clicks that sells nothing, a burst on one day, sales mostly given back, customers signed up at one address domain in a day, several sales to one payer - with the finding behind each. Three points mark the affiliate on the operator's list; a score decides nothing.
  - **A code's colour and caption** (`color`, `caption` on the picture's address and in the link maker), and **the statement as CSV** (`/affiliate/payouts/<no>/csv/`; the operator's page too).
  - **`POST /v1/affiliates/click`** for the native store: the click of an `ultrastore://r/` link, recorded as a browser's would be, the token back for the checkout.
  - Not in it: fixed boosts for hardware, baskets with several sellers, affiliate codes, sales outside the portal, UltraAccount's *Affiliate* section.
- **The store follows affiliate links** (`Apps/UltraStore`, `StoreSettings` 0.6.0, `Purchase` 0.4.0): `ultrastore://r/<handle>[/<app-id>][?s=<campaign>]`, registered beside the `code` links. The store reports the link to the catalog's payment service, keeps the token it gets for 90 days - one per app, and the last link followed - and sends it with the checkout as `ref` and `via`, from the window and from `ultrastore buy`, so a purchase in the app credits the affiliate and a new customer is bound by it. With an app in the link the store opens that app's page. The status line says whose link it was and how long a purchase counts.
- **The *Start selling* panel in every shop of the design** (`Docs/UltraStore/design/`, on the design canvas): each shop's product list - apps, games, market, video, music, books, trade, and the phone homes - ends with one more panel the size of a product card while the list holds fewer than three pages of entries, *Start selling your product or service here*, leading to the new `MerchantSignUp.dc.html`, a create-a-merchant-account page whose steps (company, shop, sign-in, the operator's review) work in the script. The frames of the lists that had outgrown their height on the canvas are resized, and two rows moved down to make room.

#### 2026-12-01 *0.1.36*
- **The games shop** (`Server/UltraStorePortal` 0.13.0; `Apps/UltraStore`): the design's `Games*` pages on the store's own games, where the catalog had a `games` category and nothing a game needs beyond an app.
  - **A `game` object in the catalog** on an app in the games category (`Docs/UltraStore/README.md`, *Settings*): the genre (action, 3D, simulation, tactics, adventure, learning, retro, board games, puzzle, racing, role-playing, sports), PEGI's content descriptors behind the age rating, how many play and whether at one screen, the controller (none, supported, required), a trailer, the minimum and recommended requirements, and whether the free download is a demo that buying unlocks. The listing form has a *Game* section that applies when the category is games; a descriptor the list does not know is refused.
  - **`/games/` and `/games/<genre>/`** on the web: the game of the week (the newest featured game), the genres with their counts, Editor's picks, new releases, *Play the demo first*, *At one screen* (local co-op), learning games, free to play, and the sponsored row; a *Games* link in the navigation. The game's page shows the genre, the PEGI rating with its descriptors, local co-op and the demo as badges, the trailer (played in the page when it is a video file), the requirements, players, controller and genre in its information, and *Play the demo* / *Play free* as the action.
  - **The API**: `GET /v1/apps?genre=` among the games; a card carries `game`; `GET /v1/apps/<id>` has it as the catalog does.
  - **The native store** reads and writes the `game` object, shows the genre, the descriptors, local co-op and the demo among a game's facts, the players, controller, requirements and demo in its information with *Watch the trailer* among the links, and finds a game by its genre in search.
- **The shops beside the app store: the marketplace, B2B trade, video, music and podcasts, books and audiobooks** (`Server/UltraStorePortal` 0.14.0, its README's *The shops*): the design's `Market*`, `Trade*`, `Video*`, `Music*` and `Books*` pages on the portal's own products, where the portal sold apps alone.
  - **A product is an app row of a product kind** (goods, offer, video, album, podcast, e-book, audiobook) with its facts beside it, so an order, its payment with the store's fee and the publisher's share, the tax invoice, the payout, the affiliate's commission and the advertisement a sale followed are the app store's own. The native store's catalog and the app pages carry software only.
  - **The marketplace** (`/market/`): deals, departments, best sellers, top sellers, new arrivals; a product's gallery, buy box, stock, delivery and returns; **a basket grouped by seller** with the free-delivery threshold and *Save for later*; **one checkout for every seller** - one payment, an order and an invoice per seller's line - the delivery followed from the order page (preparing, shipped with the tracking, delivered), a return asked for within the seller's window and refunded when the goods are back; **reviews from delivered orders only**, with the seller's reply.
  - **B2B trade** (`/trade/`): offers priced by quantity tier with the minimum order, lead time, origin and samples; a request for a quote the supplier answers from the console by mail; an order at the tier the quantity reaches, paid like any purchase, no escrow.
  - **Video** (`/video/`): topics, latest, most viewed, shorts, channels; the watch page with the player, chapters that seek, the licence, views counted, *Up next*; a paid video plays once bought and is the buyer's file.
  - **Music and podcasts** (`/music/`): new releases, the charts by plays, genres, podcasts, artists; an album's tracks or a podcast's episodes with the sample before anyone pays and the tracks playing once bought; the artist's page; the bought tracks downloaded from the order page.
  - **Books and audiobooks** (`/books/`): the book of the month, genres, editor's picks, titles in both editions, series, publishers; a title's sample, narrator, length or pages, ISBN, series and the other edition; reviews that say read or listened to the end; the bought file from the order page.
  - **The merchant's console**: *Products in the shops*, *List a product*, the product's listing and facts by kind, cover and pictures, tracks and episodes, publish and take down; the deliveries, the quote requests and the reviews.
  - **The API**: `GET /v1/products?shop=` with the shop's filters and sorts, `GET /v1/products/<id>`.
  - **Advertising in every shop, and in that shop only**: a merchant promotes a product as a publisher an app (*Promote* on the product's console page, the same campaign, words, bids, balance and report), the card is marked *Sponsored* on the shop's front page, in its search, its department or genre lists and beside a like product, and never in another shop - the Promote page lists the listing's own shop alone, a place elsewhere is refused, and the choosing code skips a listing from another shop. In a shop the category is its department, topic or genre; a search looks through the creator too; an order from the basket counts back to the click. The shops' placements are seeded not open; the operator opens them.

#### 2026-11-26 *0.1.35*
- **UltraAffiliates is drawn: nine screens on the design canvas** (`Docs/UltraStore/design/`, its README's table). The programme had rules and working pages and no design.
  - **The affiliate's pages**, in the web shop's chrome with a rail of their own: the dashboard (a period switch, clicks, sales, new customers, earnings by week and by source, campaigns, what sold, the latest commissions with what is held back of each); the link maker (where a link leads, the campaign, the link to copy, its QR code with a colour and a caption, to save as SVG or PNG); the products to promote across the shops with what each pays, filters and sorts; payouts and statements (the way of a commission, the next payout, what is released when, a statement line by line); becoming an affiliate in four steps.
  - **Two phone screens**: the dashboard, and a link with its QR code.
  - **The merchant's Affiliates page** in the admin backend's look - the boost with a slider that shows what a sale leaves each side - and **the operator's**: applications with the identity check, the payouts to pay, the record of a block.
  - **The QR code on the link screens is the real code of the link shown**: the screens' script holds the portal's encoder in small, compared with it path for path.
  - The repository's copy of the canvas index (`canvas.json`) is the canvas's again: it had fallen behind by the B2B trade screens and the operator accounts.
- **UltraAffiliates, phase 3, the money: 5 % held back for six months, and a payout a month from 25.00** (`Server/UltraStorePortal` 0.12.0, its README's *Affiliates*; `Docs/Research/UltraAffiliatesDesignProposal.md` §8). Until now an approved commission was owed whole at once, and the operator wrote a payout down when it was paid.
  - **The holdback.** When a commission is approved, 5 % of what is left of it goes into the holdback until six months after the sale was paid (`ULTRASTORE_PORTAL_AFFILIATE_HOLDBACK_PERCENT`, `_HOLDBACK_MONTHS`): of 10.00, 9.50 are in the balance after 30 days and 0.50 follow. A refund or a chargeback in that time comes out of the holdback first, then off the balance; on its day what is left is released. The superaffiliate's share is held like its commission.
  - **The statistics show it**: per currency the amount held and the next release with its day, beside pending, balance, what is on its way and what was paid; each line says what is held of it and until when.
  - **A payout a month, per currency, from 25.00** (`ULTRASTORE_PORTAL_AFFILIATE_PAYOUT_MINIMUM`): the approved commissions less their holdback, what was given back, and the holdbacks released, due on a day. A smaller balance is carried to the next month. An affiliate whose account is closed or being deleted is paid whatever is owed.
  - **Made, then paid.** *Make the payouts* on the new `/operator/affiliates/payouts/`, or `ultrastore-portal affiliates payouts` from a monthly timer, writes what to pay and where; the operator pays and marks each paid with the transfer's reference. The portal moves no money.
  - **A payout is the affiliate's statement** (`/affiliate/payouts/<no>/`): each commission with what was held back of it, what was given back, the holdbacks released, and the sum. A statement, not a tax document.
  - A blocked or banned affiliate's money waits: nothing is approved, released or paid, a payout made before the block included.
  - `affiliates maintain` now also releases holdbacks; a payout written down before this version is marked paid, and commissions approved before it have no holdback.
  - Not in it: the self-billed credit note, paying through the provider's interface, a ban's settlement in the portal, fixed boosts for hardware, the native store's links.
- **Every affiliate link has its QR code, and a page that makes both** (`Server/UltraStorePortal` 0.12.0, its README's *Affiliates*). An affiliate had links as text and nothing to print or to show in a video.
  - **The code is a picture beside the link**: `/r/<handle>/qr.svg` and `qr.png`, the same under a product's link and a recruiting link. `?s=<campaign>` is carried into the link the code holds, `size` is a PNG's width, `level` the error correction (Q unless said), `download=1` saves it. Asking for the picture counts no click. One address for a web page, a poster and - later - the native store.
  - **The portal draws it itself** (`ultrastore_portal/qr.py`): a port of the generator the framework bundles for its QR plugin, byte mode, versions 1 to 40, all four levels, the mask by the standard's penalty rules; the PNG through Pillow. No new dependency. Compared module for module with a second generator for every mask and read back by a decoder when it was written.
  - **The link maker**, `/affiliate/links/`: where the link leads (the shop, a product, becoming an affiliate) and the campaign give the link with a *Copy* button, what it earns, and the code to save as SVG or as PNG at 600 or 1200 px. The affiliate's page and the product list lead to it.
  - A campaign's name in a link is letters, digits, dots, dashes and underscores, 32 at most; anything else becomes a dash.

#### 2026-11-26 *0.1.34*
- **UltraAffiliates, phase 2: a customer an affiliate brought stays theirs** (`Server/UltraStorePortal` 0.11.0, its README's *Affiliates*; `Docs/Research/UltraAffiliatesDesignProposal.md` §8). Until now a link earned the one sale it led to, and a link to the shop earned nothing.
  - **A new customer is bound to the affiliate whose link they followed** - at sign-up, or at their first paid order - when the link is no older than 90 days and they have never paid for anything. Every later purchase and every renewal of theirs earns that affiliate the base, 5 % of the net price out of the store's fee, **and no boost**: a publisher's boost is for the link that sold the product.
  - **Another affiliate's link to a product wins that product and moves nothing**: that affiliate earns base and boost on the sale, the customer stays bound where they were. One sale, one commission.
  - **The win-back**: a customer who paid for nothing in six months and buys within 14 days of following an affiliate's link becomes that affiliate's, whether they were another's or nobody's (`ULTRASTORE_PORTAL_AFFILIATE_WINBACK_MONTHS`, `_WINBACK_DAYS`). Nothing else moves a binding.
  - **The binding follows the customer's account**: suspended while it is closed or its deletion is asked for, back with it, removed when it is erased - the commissions it earned stay. A ban or the erasure of the affiliate ends it; nobody is their own customer.
  - **A referred customer who becomes an affiliate has their affiliate as superaffiliate**, whatever recruiting link they applied through.
  - **An order knows the account that bought** (`Order.buyer`): whoever is signed in on the buy page, the person of the access token sent as `Authorization: Bearer` with `POST /v1/checkout`, and a guest's order once its owner opens it signed in under the same address. `POST /v1/checkout` takes `via`, the last link followed, beside `ref`.
  - The account page says *Who referred you*; an affiliate sees how many customers they have and each sale as "your customer no. N", never who.
  - Not reached yet: purchases made in the native store, which neither signs in at the portal nor sends a link, and guests' purchases - they bind nobody.

#### 2026-11-26 *0.1.33*
- **The store tells the payment service where the buyer is.** The price includes the VAT of the buyer's country, and the checkout sent none: every purchase made in the store was taxed at the seller's rate, whoever bought. `POST /v1/checkout` now carries `country` - the first of these that is a country (`BuyerCountry`, `Purchase.h`): a new **Country** field on the Settings page (`purchase.country`), the country of the account the store is signed in to, the region of the system's language (`de-AT` is Austria; `zh-Hant-TW` is Taiwan, the script is not the country; `es-419` names none). The last is a guess, so the field shows what an empty one gives and anyone can set it right. With none of the three nothing is sent and the service reckons with the seller's, as before. `ultrastore buy ... --country <CC>` on the command line. The two new texts are in all 29 languages.
- **A code stays in force for 90 days, where it was 30** (`StoreSettings::kCodeDays`). The owner decided one window for a link and a code in the affiliate programme (`Docs/Research/UltraAffiliatesDesignProposal.md`), and the store's was the only one built. The status line and the hint under the code field are written from the constant and follow it; the command line's help said "(30 days)" in so many words and says 90.
- **A deleted account is kept for 90 days, where it was 30.** The account page promised "30 days" in two texts while the number lived in the account service's settings; a service set to anything else made the texts untrue. The service's default is 90 now (`Server/UltraStoreAccount` 0.3.1, `ULTRASTORE_ACCOUNT_DELETION_GRACE_DAYS`), and the two texts take the number from one constant, `kDeletionGraceDays` (`Account.h`). A deployment that sets the variable keeps its own number: set it to 90 with the store's.
- **The README's *Affiliates and codes* says where it stands.** It described the two-tier scheme of the admin backend as the decided one. A note at its head now names UltraAffiliates as the programme going forward, and what of the section carries over (the code kept by the store, the links, the QR codes) and what does not (the two tiers, a merchant's own ledger). `Docs/UltraStoreAdmin/README.md` carries the same note.
- **The two texts about deleting an account carry the 90 days in all 29 languages** (`media/locale/*/UltraStore.json`). Reworded to take the number from one constant, they became new keys, which every language would have shown in English. Each language keeps the wording its catalogue already had for the text, with the number as the placeholder.
- **UltraAffiliates, phase 1: product links** (`Server/UltraStorePortal` 0.10.0, its README's *Affiliates*; `Docs/Research/UltraAffiliatesDesignProposal.md`). Off unless `ULTRASTORE_PORTAL_AFFILIATES=1`.
  - **Free for the publisher, and every paid app is in it.** An affiliate's link to an app - `/r/<handle>/<app>/` - earns 5 % of the net price of the sale it brings, paid out of the store's fee; the publisher's share is untouched. A publisher's owner may add a boost of 1 to 45 % on an app, a category or everything, which comes out of the publisher's proceeds of that sale and of no other.
  - **The last link to the product wins it, for 90 days**, when it was followed by a person - a page fetched as a picture or in a frame counts nothing. The buyer themselves, the seller's own people and an affiliate who is not active earn nothing.
  - **A superaffiliate** - whoever's recruiting link brought an affiliate in - earns 10 % of that affiliate's commissions on top, at the store's cost, one level up and no further.
  - **Pending for 30 days, then approved**; a refund or a chargeback takes a commission, the superaffiliate's share and the publisher's boost back in the proportion of the money.
  - **An affiliate is a person the store knows**: a phone number proven by a texted code (or confirmed by the operator where the portal has no text gateway), and an identity document the operator has seen and written down - no picture is kept, and one person has one profile.
  - **Blocked or banned** affiliates earn nothing; each case has a record that is only ever added to, which the affiliate sees the reasons of at once and can answer.
  - The affiliate's pages, the publisher's *Affiliates* page and the operator's; `ultrastore-portal affiliates maintain` for the daily work. The portal moves no money: the operator pays an affiliate and writes the reference down.
  - Not in this phase: the binding of a customer to an affiliate, the holdback, statements, codes, fixed boosts for hardware, the native store's links.
- **An account can be closed, deleted and brought back** (`Server/UltraStorePortal` 0.8.0, its README's *Leaving an account*). The portal had no way to leave at all: the account service it replaces deleted an account after a grace, and the portal, which is every service's sign-in, had neither a page nor a line of code for it.
  - **Closed**, by the person with the password: signed out everywhere, every service's access ended, nothing signs in. The account is kept whole for a year (`ULTRASTORE_PORTAL_ACCOUNT_CLOSED_DAYS`, 365). Signing in with the right password in that time offers *Reactivate my account*, and it is as it was left; a forgotten password can still be reset. A wrong password says what it always says, so only the owner learns the account is closed.
  - **Deleting**, asked for the same way: the account stays usable for 90 days (`ULTRASTORE_PORTAL_ACCOUNT_DELETION_GRACE_DAYS`), its page says the day it goes, and *Keep my account* takes the request back.
  - **Erased**, when the days are over: the row stays under its id with the address replaced and free again, the name and the password gone, every grant, token, sign-in, consent and membership removed, and the audit rows it acted in naming `account <id>`. `ultrastore-portal accounts maintain` does it, from a daily timer, and is safe to run again; `accounts leaving` lists who is on the way out, by id.
  - A mail goes out at a closing and at a deletion request, with the day and the way back. An operator and the owner of a publisher cannot leave this way, and the page says why. Orders and receipts are not the account's and stay.
- **The store's fee and the publisher's share of a sale** (`Server/UltraStorePortal` 0.7.0, its README's *Buying*). Until now the portal recorded what a buyer paid and nothing about who it belonged to: `/console/sales/` said so itself ("before the payment provider's fees and the store's share"), and its README listed the split as not built.
  - The store keeps **15 %** of every payment (`ULTRASTORE_PORTAL_STORE_FEE_PERCENT`, from 0 to under 100; a value outside that, or not a number, stops the portal at start) and the rest is the publisher's. The split is written on the payment when the money moves (`Payment.fee_percent`, `store_fee`; `billing/split.py`), to the cent, half up, and never reckoned again: a fee changed later leaves earlier sales as they were.
  - A refund and a chargeback give the fee back in the proportion of the money given back, and the last cent of a payment returns whatever of its fee is left, so a payment refunded in parts nets to nothing on both sides (19.90 at 15 %: fee 2.99; 5.00 back returns 0.75, the other 14.90 the remaining 2.24). A renewal is split like a sale.
  - `/console/sales/` shows each payment with the store's fee and the publisher's share, and *Your share* per currency in place of the net alone; the operator's order page shows the same with the percentage each payment was sold under.
  - Payments recorded before get the split when the database is migrated (`billing/migrations/0002_payment_split.py`), at the fee configured then.
  - Not in it: VAT (the fee is reckoned on the amount paid until the portal knows the tax in it), the payment provider's fee, invoices and payouts.
- **VAT, tax invoices and payouts** (`Server/UltraStorePortal` 0.9.0, its README's *Buying*). A receipt said of itself that it was "not a tax invoice", the store's fee was reckoned on a price with the tax still in it, and nothing said what a publisher had been paid. All three are off until the store is configured as the seller (`ULTRASTORE_PORTAL_SELLER_NAME`, `SELLER_ADDRESS`, `SELLER_VAT_ID`, `SELLER_COUNTRY`); without them the portal behaves as 0.8.0.
  - **The tax comes out of the price**, at the rate of the buyer's country on the day the money moves; the fee is 15 % of the net and the publisher's share the rest (19.90 at 19 %: 3.18 tax, 2.51 fee, 14.21 share). The buy page asks for the country, a client sends `country` with the checkout, and with none it is the seller's. Outside the EU no EU tax is charged, and the payment says so.
  - **The rates are the operator's**, on the new `/operator/tax/`: a rate for a country and a day, replaced when entered again, a later day being a change to come. `ultrastore-portal money seed-rates` loads a starting table marked *to be checked* - the sources consulted disagreed on two countries, so it is loaded by hand and not by a migration. A member state with no rate is charged the seller's, and the tax page counts those payments.
  - **An invoice for every payment and a credit note for every refund and chargeback**, in one series without gaps, each a copy of what it says as it stood. The buyer's *Receipt* link shows it; a credit note names the invoice it takes back and returns the tax in the proportion of the money.
  - **A quarter's net, tax and total by country and rate**, on the tax page and from `money quarter`.
  - **Payouts.** A sale's share is due 30 days after it was paid, what is given back comes off at once, and a sum under the minimum is carried - so a refund after a payout comes off the next one. *Make the payouts* on `/operator/payouts/` (or `money payouts`) writes them; **the portal moves no money**: the operator pays and marks a payout paid with the transfer's reference. The publisher's owner - and nobody else in the publisher - says where the share goes; `/console/sales/` shows what is not paid out yet and every payout with its statement.
  - Correcting a rate for the same country and day was refused as "already exists" by the first form; the test found it, and the form no longer checks what the page is there to replace.
  - Left for a tax adviser and a later version: the reverse charge for business buyers, the evidence of a buyer's country beyond what they said, taxes outside the EU, paying through the provider's interface, and the self-billed document a payout is to a publisher.

#### 2026-11-26 *0.1.32*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-25 *0.1.31*
- **Advertising: the console around a campaign** (`Server/UltraStorePortal` 0.6.0, its README's *Advertising*, *The console*; the first half of phase 2 of `Docs/Research/UltraAdsDesignProposal.md`).
  - **Search words of the publisher's choosing**, each matching every word in any order, the words together, or exactly the search - and words a campaign is *never* shown for. A campaign with its own words is shown for those searches and no others. The relevance floor still holds: the listing itself must hold half of what was searched, so a word bought for a listing that has nothing to do with it shows nothing at any price.
  - **What people searched** when a campaign was shown, with the click rate. A search is named only once it was shown often enough to be many people's; a rare one is counted under *other searches*. Kept a month.
  - **An offer per place**, suggestions read from a campaign's numbers, and **the report as a CSV file** (a search that a spreadsheet would run as a formula is written as plain text).
  - **Roles**: of a publisher's people Marketing runs the campaigns, Billing pays into the balance, Analyst reads; the apps, listings and releases stay an owner's and a developer's.
  - **The advertising policy** as a document with versions, accepted where a campaign is started or changed; a new version makes every campaign wait until its publisher accepts it. None is seeded: the operator writes it.
  - **The library** (`/promote/library/`, `GET /v1/promote/library`): every advertisement that runs or ran in the last twelve months, for anyone - what, who pays, when, where, for which searches.
  - ***Not this one again*** on every advertisement, remembered in the browser alone: the store is not told who hid what.
  - The operator's page gains revenue by day and the policy in force. Not built yet: several listings in one campaign, banners with their review queue, fixed slots, invoices.

#### 2026-11-24 *0.1.30*
- **Advertising in the store: sponsored listings** (`Server/UltraStorePortal` 0.5.0, its README's *Advertising*; UltraAds, phase 1 of `Docs/Research/UltraAdsDesignProposal.md`). Off unless switched on (`ULTRASTORE_PORTAL_PROMOTE=1`).
  - **A publisher promotes an app** from its console page: *where* - every shop and marketplace with its places, this shop's ticked and the others listed (the shops that are not built yet as *not open yet*) - *how much* a day, *how long*. The app's own card then appears, marked *Sponsored*, in a search it answers, at the top of its category, in a row of its own on the front page and beside apps of its category.
  - **Chosen from what is on the page and never from who is looking**: the search words, the category, the app beside it, the system. The choosing code is handed no request, session or account. *Why this ad?* on every advertisement says who paid and what matched, and takes a report.
  - **Money moves no unpaid result.** The store's search and its order stay as they are; the editor's picks are not for sale. An advertisement that does not answer the search is not shown at any price, and a short list does not repeat above itself an app it already shows.
  - **Paid per click, from a prepaid balance**: the winner pays what it took to stay ahead of the next publisher's offer, never less than the placement's floor, which the operator sets. A click is charged once; the publisher's own click, a burst from one address and what the operator credits back are not charged. At zero the campaigns wait, and the publisher is mailed before. Paying money in is a second switch (`ULTRASTORE_PORTAL_PROMOTE_TOPUPS`), off until the store writes tax invoices: until then a balance is the operator's voucher.
  - **Counted without following anyone**: shown, clicked, spent, installed and ordered are numbers per campaign, place, country and day. A click row holds no account and no address and goes after a month. An order counts for a campaign through the token the buyer's own store kept and sent with the checkout (`POST /v1/checkout`, `promote`); a country that rests on a handful of showings is folded into "other".
  - **The operator's page** (`/operator/promote/`): the placements with their floors, every campaign with *Stop* and its reason, vouchers, clicks to credit back, revenue by place, the settings.
  - **For a store's client** (not used by the native store or the web store yet): `POST /v1/promote/decide` - refused when it carries an `Authorization` header - `POST /v1/promote/events`, `GET /v1/promote/why/<token>`.
- **One sign-in for every service: the portal is an OpenID Connect provider, and the account can have an address of its own** (`Server/UltraStorePortal` 0.4.0, its README's *One sign-in for every service*). A shop, a service or a merchant's own site sends a person to the account and learns from it who signed in - the way "Sign in with Google" works, by the same protocol - without ever seeing the password.
  - **The provider** (`identity/`): the authorization code flow with PKCE (S256) and no other; the discovery document, the keys (`/oauth/jwks`), `/oauth/authorize`, `/oauth/token`, `/oauth/userinfo`, introspection for a service that is handed other services' tokens, revocation, and sign-out from a service. Identity tokens are signed RS256 with a key from a PEM file or one made on first use, rotated with `oidc rotate-key`. Written on the `cryptography` package the portal already had: no new dependency.
  - **The account at its own address**: `ULTRASTORE_PORTAL_ACCOUNT_URL` (in production `https://account.ultraos.eu`) is a second host the same application answers - the account's pages at its root and the provider's endpoints, nothing of the store. The store's host then has no password page: it signs people in through the account like any other service, each host keeps its own session cookie, signing out at the account signs the store out, and the store's *Sign out* signs both out. Unset, everything stays under the store's root as it was. The address is the issuer inside every token: it is chosen before the first service is registered and not changed.
  - **Services**: registered in the admin site or with `ultrastore-portal oidc client`; a server's secret is shown once and kept as a hash. One of ours (`--trusted`) needs no consent page and sees the same subject for a person as our other services; every other service is asked for on a consent page and gets a subject made for it alone, so two of them cannot compare. An application on the person's own machine registers `http://127.0.0.1/...` and is answered on whatever port it got.
  - **What is taken back**: a code shown twice takes back what the first showing got, a refresh token shown twice ends its grant, a new password ends every grant and every other sign-in, and a person sees on their account's page which services they signed in to and takes the access back.
  - **After an independent review of the code**, each finding fixed with a test: `prompt=login` is satisfied only by a password typed after the account asked; an application on the person's own machine is asked for every time, ours or not; a refused code or token no longer counts towards the slow-down that guards client secrets (it let anyone shut a service's sign-in); the store's sign-in no longer loops once the account's session is older than two weeks; the password given again, or someone else signing in, no longer leaves the store signed in after a sign-out; a refresh that asks for less keeps the whole grant; a client switched off holds no good tokens; the mailed confirmation link signs in once and never replaces whoever is signed in; a password set in the admin site or on the command line ends every grant too; malformed tokens, credentials and addresses are refused instead of answered with an error page; with two hosts the cookies are `__Host-` cookies and neither host trusts the other's forms.
  - Not yet run against the OpenID Foundation's conformance suite and not reviewed from outside the project; both come before a service that is not ours is registered. No second factor at the sign-in yet.

#### 2026-11-23 *0.1.29*
- **The portal's developer console keeps what was typed, and the portal is on Bootstrap** (`Server/UltraStorePortal` 0.3.0, its README's *The pages*).
  - **No release before the listing is filled in.** An app's page offered *New release* from the moment the app existed, and the release then could not go to review. Until the listing has what a review needs - a summary, and for an app a description, a category, an icon and a screenshot - the page offers *Edit the store listing* in its place, and `/console/apps/<id>/releases/new/` sends back to the listing.
  - **The icon and the screenshots are saved where they are chosen.** *Add screenshot* and the icon's file field each reloaded the listing page and lost whatever had been typed into it. The pictures are now dropped on, or picked through, an upload area and uploaded at once, each by a request of its own (`POST .../icon/`, `.../screenshots/`); the page draws the new picture and what the listing still lacks without loading again. The icon is no longer a field of the listing form.
  - **A field shows only while it applies**: price, currency, trial days and free updates only for an app that is not free, *Updates until* only for free updates until a date, *Source url* only for an open-source app, *Successor* only for a deprecated one, *Category* only when creating an app (not a runtime or a library); a package's processor offers *universal* for macOS and *wasm32* for WebAssembly only. The server agrees with the page: a hidden field's value is not kept and its errors keep nothing from saving (`DependentFieldsMixin`).
  - **A package is edited after its upload.** While its release is a draft or has changes requested, a package's system, processor, needs and entry are corrected in a dialog (*Edit* in the packages table; `.../packages/<n>/edit/`) - a slip no longer means removing the package and uploading the archive again. The archive and its SHA-256 stay as uploaded, the entry is looked up in the stored archive again, and every edit is in the audit log (`package.edit`). In review and once published the packages are closed, as the release is.
  - **Packages are added and removed in place**, with the upload's progress shown; an error is named at its field and the chosen archive stays chosen, and release details typed on the same page are not lost.
  - **Bootstrap 5.3** for every page - the store, the accounts, buying, the console, the operator's - in place of the portal's own classes: its grid, forms, buttons, cards, tables, alerts, navigation (collapsing on a phone) and dialog, themed by `portal.css` to the design's colours, radii and pill buttons. Bootstrap and Dropzone 6.3 (the upload areas) are copied into `static/portal/vendor/` as published; nothing is fetched from another host and there is still no front-end build.
  - Every in-place address answers a browser without the script as before, with a redirect and a message.
- **A portal password is 8 to 64 characters** (`Server/UltraStorePortal`): the shortest stays at 8 and there is now a longest, 64 - counted in characters of Unicode text, not in bytes, so "ä" or "€" is one. The rule is checked wherever a password is chosen (sign-up, a reset, a change, `createsuperuser`) and never at a sign-in: an account whose password is older than the rule and longer keeps it until it is changed. The two numbers are named once (`PASSWORD_MIN_LENGTH`, `PASSWORD_MAX_LENGTH` in `settings.py`); the sign-up page said "twelve characters or more" after the minimum had become 8 and now says what is checked.
- **The B2B trade variant of the design** (`Docs/UltraStore/design/Trade*.dc.html`, on the design canvas): a sourcing marketplace in the manner of Alibaba - the home with the products / suppliers search, the request-for-quotation box, categories, ready-to-ship products priced by quantity tier, verified suppliers and the trade-assurance steps; a product whose quantity picks the price tier and computes the total and the deposit; a supplier's profile with what the operator verified; the buyer desk with a request's quotes compared and awarded into an order in escrow; the phone's source screen. The design README says what of it exists (merchant verification, the payment service, submissions and review) and what does not (buyer companies, price tiers, quotations, escrow, disputes).

#### 2026-11-20 *0.1.28*
- **The portal sells** (`Server/UltraStorePortal` 0.2.0, its README's *Buying*): the checkout, the licence and the signed download link for paid apps, with the protocol the store's client already speaks (`Apps/UltraStore/core/Purchase.cpp`; the catalog's `payment_url` is the store's root, `licence_key` the licence key's public half, both written once the store is configured to sell).
  - **An order** from the store's app (`POST /v1/checkout`) or from an app's page (*Buy on the web*, with an email for the receipt), priced from the listing; `/pay/<order>/` hands the buyer to **Skrill Quick Checkout**, and only Skrill's signed server-to-server report (`POST /v1/skrill/status`: signature, amount and currency checked against the order) pays it - a repeat changes nothing, a forgery is refused, the browser's return proves nothing.
  - **The licence** `ULIC1.<payload>.<signature>` (Ed25519, what the purchase includes, a subscription's `valid_until`), the numbered receipt, the buyer's mail, and the buyer's page of a purchase (`/orders/<order>/?secret=`: licence, `licence.ulic`, receipt, a download per system).
  - **The signed link**: a paid app's packages without a trial under `v1/restricted/`, served by nginx's `secure_link_md5` to a link the portal signs for the order's buyer for ten minutes (`POST /v1/orders/<order>/download`).
  - **Subscriptions** (monthly, yearly) through recurring billing: renewals extend the paid period and re-issue the licence under the same id, a failed one is `failing` through the grace days, the buyer cancels from the store or the order's page.
  - **Refunds and chargebacks**: the operator's refund from `/operator/orders/` through Skrill's API, whole or in part; a chargeback from Skrill's report; the licence taken back when everything paid is reversed.
  - **Sales for a publisher** (`/console/sales/`: every payment and reversal, the net per currency, never who bought), orders for the operator.
  - A **test provider** for a developer's machine (`ULTRASTORE_PORTAL_PAYMENT_PROVIDER=test`, with `DEBUG` only): a button in Skrill's place that sends the same signed report through the same code.
  - Not exercised against Skrill itself yet: a sandbox run is the next step. Tax invoices, VAT and payouts to publishers are not built.
- **MySQL is the portal's production database** (decided 2026-11-20): the tests run on MySQL 8.0, PostgreSQL and SQLite in CI.
- **The UltraStore portal** (`Server/UltraStorePortal`, its own README): one Django application for the whole store under one root, `https://store.ultraos.eu`, built to replace the small services (`Server/UltraStoreMarket`, `UltraStoreAccount`, `UltraStorePay`) and the two desktop tools on them (`ultrastoreadmin`, `ultrastoreop`). 0.1.0 is the essential path:
  - **accounts** - sign up with a mailed confirmation link, sign in, password reset;
  - **the developer console** (`/console/`) - apply for a publisher account with the terms in force accepted, create an app, its store listing with icon and screenshots, a release with a package per system and processor (hashed on upload, checked to be the archive its name says and to hold its entry, private until published), *Send for review*, withdraw, unpublish;
  - **the operator's pages** (`/operator/`) - publisher applications approved or rejected, releases reviewed (*Download build*, approve and publish, request changes, reject), apps suspended and picked for the front page, reports closed with the line the reporter reads, every step in the audit log; Django's admin site for the records;
  - **the store's web pages** - Discover, categories, search, an app's page with screenshots, what's new and direct downloads, a publisher's page, *Report a problem*;
  - **the JSON service** (`/v1/`) - the one signed `catalog.json` (schema 2, as `Catalog.cpp` reads it, with its Ed25519 signature, an `ETag` and a sequence that only moves when the content does), the apps as a filtered, paged list, one app, the categories, a publisher, the signing key, and the native store's report door.
- **Decided with it** (2026-11-20): one store and one catalog, no private or per-publisher catalogs and no publisher keys; every URL under the one root; no compatibility with the earlier services, which were not in use - only the catalog's format, the buyer client's, is kept.
- **The review pipeline** (the README's *The operator tier*, *What do the automatic checks do?*): the marketplace service runs the checks behind the ones it makes at once, in the background once a submission's packages are in the store - `scans` (the archives walked for paths that escape, links outside, a zip bomb, an installer; a virus scanner through `ULTRASTORE_MARKET_SCAN_COMMAND`), `entry` (the file the store launches is in the archive), `smoke` (a sandbox runner through `ULTRASTORE_MARKET_SMOKE_COMMAND`, not run without one) and `listing` (what the store's page needs) - and keeps each check's findings with the submission (schema 4); a failed scan or entry makes it `failed_checks`; `POST /v1/submissions/{id}/checks` runs the pipeline again. The `scan` extra opens 7z and tar.zst packages.

#### 2026-11-20 *0.1.27*
- **The package store** (the README's *The operator tier*, *Where do a merchant's packages go?*): the marketplace service keeps the packages a merchant uploads with a submission (`POST /v1/submissions/{id}/packages/{sha256}`, the bytes signed like every request, hashed and kept under `<sha256>.<format>` in `ULTRASTORE_MARKET_PACKAGE_DIR`); the `packages` check waits for them and a release is refused while one is missing; the operator downloads a build (`GET .../packages/{sha256}`); the publish lays the uploaded packages out beside the catalog (`packages/`, `restricted/`) under `ULTRASTORE_MARKET_CATALOG_URL`. A package not uploaded keeps the merchant's URL.
- **The operators' second factor and the forgotten password**: two-factor sign-in with an authenticator app (`/v1/operators/me/two-factor/setup | enable | disable | recovery-codes`, the sign-in's `totp` or `recovery_code`, 401 `two_factor_required`), a reset code by mail (`/v1/operators/password/forgot | reset`, `ULTRASTORE_MARKET_SMTP_URL`), an admin's reset of another's second factor; `ultrastore-db` 0.4 shares the TOTP and code helpers with the account service. Both services now log their own lines (a mailed code on a machine without a mail server).

#### 2026-11-20 *0.1.26*
- **Operator accounts with roles** (the README's *The operator tier*, *Who sits at the operator's window?*): the marketplace service keeps the operator accounts (`operators`, schema 3: email, scrypt password, a role - admin, reviewer, support, auditor) and `POST /v1/operators/signin` answers a signed session (`ultrastore-db` 0.3, `operator_session`: `op1.<payload>.<hmac>`) that the account service verifies with the shared secret (`ULTRASTORE_MARKET_OPERATOR_SESSION_SECRET`, `ULTRASTORE_ACCOUNT_OPERATOR_SESSION_SECRET`), so one sign-in reaches both with the same name and role; every operator call of both services names a permission and refuses the rest (403 `forbidden`); the audit logs name the person; `GET /v1/operators/me`, `GET|POST /v1/operators`, `PUT /v1/operators/{id}`. The static operator tokens stay the bootstrap admin. The design's `SuperOperators` artboard.

#### 2026-11-19 *0.1.25*
- **The account tier** (the README's *The account tier*; the design's `Account*` pages): the account service `Server/UltraStoreAccount` - sign up with the mailed code, sign in with the password and the second factor (TOTP with recovery codes), the sessions as devices, the profile and the settings, the email moved after a code, the password changed with the other machines signed out, the licences attached to the account and counted in seats, the notices (the operator's customer messaging, and the service's own security notices), the data archive released by the operator and downloaded once, the deletion with its 30-day grace, the operator's users API and its hash-chained audit log; `POST /v1/maintenance` for the daily timer. The store's side (`Account.h`): the session in `<root>/account.json`, readable by the owner alone; the licences kept in step both ways at a sign-in (`SyncLicencesWithAccount`, the `AccountSync` job); the header's *Sign in* pill, the person's initials and name once signed in; the sign-in page with its steps and the account page with its rail - profile, security and sign-in, devices, purchases and licences, notifications, privacy and data (`ui/StoreAccountPage.cpp`); the Settings page's account service of one's own; `ultrastore account signup | verify | signin | signout | me | devices | licences | notices | sync`. The catalog names the service (`account_url`, schema unchanged). Tests: `Tests/UltraStore/test_account.cpp`, the service's own under `Server/UltraStoreAccount/tests`.
- **Customer messaging decided**: a notice on the account, written by the operator or the service, kept under Notifications and sent by mail; a merchant never reaches a buyer directly - its message is relayed through the marketplace service with the order as the key, later (the README's *The account tier*).
- **Merchant self-service** (the README's *The operator tier*, *How does a merchant join?*): the marketplace service's applications - `POST /v1/merchants/apply` with the shop's name, contact, email, website and description and the key that will sign its submissions, the application signed by that key; `GET /v1/applications/{id}?secret=` for the applicant; the operator's queue, approve (the merchant registered with that key and profile) and reject with a reason - and the merchant's own profile, `PUT /v1/merchants/me` (name, contact, website, description; a key given is the rotation, signed with the old one). The merchants gain a website and a description (schema 2, the columns added to a 0.1 database); the publish names the publisher's page from the website. The design's `AdminMarketplace` artboard and the applications section of `SuperMerchants`.

#### 2026-11-19 *0.1.24*
- **The e-book and audiobook shop variant of the design** (`Docs/UltraStore/design/Books*.dc.html`, on the design canvas): the shop's chrome as a book shop in the manner of Audible - the home with the book of the month in both editions, continue listening and reading with the place kept between the audiobook and the e-book, the genres, the editor's picks, Books Plus (one credit a month through the store's subscription, the book kept), a series with the next part on pre-order; a title's page with the editions, the narrator, the chapters both editions share, reviews and the author's and narrator's share of the price; browse with working format, genre, language and Plus filters; the library with progress, the device the place was last kept on, bookmarks, highlights and the files on the machine; the phone's listening screen with chapters, skips, speed, the sleep timer and *read here*. A design only: UltraViewer's e-book viewer, UltraCanvas Audio's M4B playback and the store's subscriptions exist, a book catalogue does not; every book, author, narrator and figure is sample data.

#### 2026-11-19 *0.1.23*
- **The music streaming variant of the design** (`Docs/UltraStore/design/Music*.dc.html`, on the design canvas): the shop's chrome as a streaming service - the home with the library rail, mixes, new releases, the charts and podcasts; an album page with the track table and the artist's share of the subscription; an artist page with working discography filters; search with working type and genre filters; the phone's Now playing with lyrics; the now-playing bar on every desktop page. A design only: UltraCanvas Audio and the store's subscriptions exist, a streaming service does not; every artist, album and figure is sample data.
- **The account pages of the design** (`Docs/UltraStore/design/Account*.dc.html`): sign up, sign in and the email code with working steps, the profile, security (two-factor, passkeys, sign-in history), devices with licence seats, notifications, privacy and data, payment methods, subscriptions, purchases and licences, orders and invoices, the phone's account and sign-in pages, the password reset and two-factor setup flows with the delete confirmation, and the operator's users page - shared by every shop on the canvas. A proposal: the store has no accounts today; the README says what an account service would tie together.

#### 2026-11-19 *0.1.22*
- **The ULTRA OS Project's own apps go through the marketplace** (decided
  2026-11-18, the README's *The operator tier*): the project is the merchant
  `ultra-os-project`, its admin backend submits each release, and the
  public catalog has one writer, the marketplace's publish; the merchant
  backend's `publish` stays for a store of one's own. The README names what
  the handover needs - the operator's key committed as `keys/market.pub`
  and announced by a last catalog signed with `publish.pub` (which the
  admin backend cannot do yet), a first sequence above the public
  catalog's, the project's codes leaving the public catalog - and a new
  section, *Packaging an application for the store*, on
  `scripts/package-store-app.sh`.
- **Open starts an app on its runtime layer.** The store installed an app's
  runtime and libraries beside it and then started the app with nothing on
  its library path, so an app whose package left the runtime out installed
  and did not start - and every package had to carry the whole runtime, a
  hundred megabytes each. `PlanLaunch` (`StoreQuery.h`) now puts the
  components the app was installed with - the exact versions of its
  `depends`, and theirs in turn - first on `LD_LIBRARY_PATH` (a component's
  `lib/`) or `PATH` (its folder, on Windows), and names the runtime's folder
  in `ULTRACANVAS_RUNTIME_DIR`, where the framework finds media and
  UltraNet's plug-ins after the app's own. A self-contained app (no
  `depends`) starts as before; on macOS nothing is added, an app there being
  a bundle with its own `Frameworks/`. The README's *Packaging an
  application for the store* describes the three package shapes of
  `scripts/package-store-app.sh`.

#### 2026-11-17 *0.1.21*
- **The video portal variant of the design** (`Docs/UltraStore/design/Video*.dc.html`, on the design canvas): the shop's chrome as a portal with channels - the home with the sections rail, topic chips, the video grid, Shorts and live; the watch page on the UltraCanvas video element with chapters, captions, the channel row, comments, up next and the transcript; a channel page with working sort and kind filters; the creator's Studio with the upload, the details form and the videos table; the phone's watch page. A design only: the video element and UltraVideo's export exist, a portal service does not; every channel, video and figure is sample data.
- The marketplace variant's write-up names the store's own payment service and Skrill Quick Checkout's hosted page for payment, as the store README decides it, in place of a reference to the UltraPress proposal; the variants are UltraStore's own business.

#### 2026-11-17 *0.1.20*
- **The marketplace variant of the design** (`Docs/UltraStore/design/Market*.dc.html`, on the design canvas): the shop as a general marketplace with many sellers - the home with deals, departments, best sellers and top sellers, a product page with the buy box, other offers, reviews and questions, search and browse with working department, price, rating, delivery and condition filters, the basket grouped by seller with the checkout steps, and the phone's home. The words are the standard set's `Shopping.json`; payment is the store's own payment service with Skrill Quick Checkout's hosted page, as the store README decides it. A design only: every product, seller, price and rating is sample data.

#### 2026-11-17 *0.1.19*
- **The games shop variant of the design** (`Docs/UltraStore/design/Games*.dc.html`, on the design canvas): Discover, a game's page, the genre browser with working genre, price, age-rating and players filters, and the phone's Discover - the shop's chrome with a violet accent, covers where the apps have icons, the genres Action, 3D, Simulation, Tactics, Adventure, Learning (by age band), Retro, Board games, Puzzle, Racing, Role-playing and Sports, and on the game page the PEGI rating with its descriptors, players and co-op, controller support, a trailer, system requirements and a demo. A design only: the catalog knows the category `games` and none of those fields yet; every game on the pages is sample data.

#### 2026-11-16 *0.1.18*
- **The web store's `site/` never carries a test key.** A build configured
  with `-DULTRASTORE_WEB_TEST_KEYS` - every CI build, since the browser
  test's fixture catalog is signed with a key made for it - compiled that
  key into the one module there was, so no run left a `site/` a store could
  be published with. Under emcmake the option now builds a second module
  from the same sources, `ultrastore-web-test.wasm`, that trusts the store's
  keys and the test keys; it stays beside `site/`, and `site/`'s
  `ultrastore-web.wasm` trusts `Apps/UltraStore/keys/*.pub` and nothing
  else, whatever the build was configured with. No new keys were needed:
  the production key is the one already there, the native store's.
  Natively the option still adds the keys to the one program, which is a
  tool to look at a publish folder.
  - The browser test holds the build to it: the store's module's bytes hold
    the store's keys and not the fixture's (the test module, which holds
    both, is the control), it is the module the 150 KB Brotli budget is
    measured on, and served in the test module's place it runs and refuses
    the fixture's catalog.
  - `test/stage-store.mjs` stages the store the test opens - the fixture
    with the test module, the loader, the catalogues and the runtime laid
    over it as the admin backend's publish lays a `site/` - and
    `wasm-build.yml` uploads it as `preview/` beside `site/` in the run's
    `ultrastore-web-dynamic` artifact (the framework's changelog has the
    workflow's side of it).

#### 2026-11-14 *0.1.17*
- **The web store** (`Apps/UltraStore/web`, `Docs/UltraStore/WebstoreBrief.md`): the shop's Discover, categories and app pages as an UltraCanvas application a browser runs - a side module on the UltraCanvas runtime, from the UltraCanvas extension when it is installed and from the site's `runtime/<hash>/` otherwise - served from the catalog base by the admin backend's publish. The catalog comes from the site's own origin and is verified in the browser (UltraCrypt through the runtime, WebCrypto's Ed25519 as the fallback) against the keys built in and the ones an accepted catalog announced, with the sequence check; a catalog that does not verify is not shown. *Install*, *Try* and *Buy* open the native store's `ultrastore://app/<id>` link; the page offers the store's download where the link finds none. Every page has an address (`?page=app/<id>`, the published `app/<id>/`), with an HTML shadow for search engines and the moment before the module paints. The site carries the translation catalogues and the module fetches the visitor's language's before it draws. Builds natively as `ultrastore-web <publish folder>` with the demos.
- **The catalog's picture variants**: `icon_variants` and `screenshot_variants`, entries `{format, width, url}`, read leniently and written when present - the pictures at the web store's sizes and browser formats, which it picks by the format the browser decodes and the device pixel ratio, never resizing in the browser. A store that does not know the keys is unaffected.
- The catalog's writer keeps a price or an update date set on an entry before its model or period is: the admin's `app set` fields no longer vanish between two commands.

#### 2026-11-12 *0.1.16*
- **The operator's window and command line.** `Apps/UltraStoreOperator`,
  `ultrastoreop` (its own README and changelog): the marketplace service's
  operator side - the merchants, the review and the publish, the reports,
  the notices, the terms and the policy, the audit log - on the service's
  API with the operator token. The service (0.2.1): `GET /v1/released`
  says the last publish's sequence as `published` beside the last
  release's `sequence`.

#### 2026-11-12 *0.1.15*
- **Report a problem.** The app page gets *Report a problem* when the
  catalog names the operator's marketplace service (`market_url`): the
  kind and the text go to the service's reports, the licence names the
  reporter when the app was bought here, and the outcome the operator
  gives shows on the page after a refresh. `ultrastore report
  <catalog.json> <app-id> <kind> <text>` and `ultrastore reports` do the
  same from the command line; the receipts are kept in the settings.
- **The operator publishes the catalog.** The marketplace service (0.2.0)
  generates the signed `catalog.json` from the released submissions
  (`POST /v1/publish`): the merchants' components as sent, the
  publishers, the trusted keys, the payment service, `market_url`; the
  operator's signing key is kept by the service and `GET /v1/publish/key`
  gives its public half for the store's keys.

#### 2026-11-12 *0.1.14*
- **The marketplace service** (`Server/UltraStoreMarket`, milestone 8):
  the operator tier's records in one service - the merchants with their
  keys, signing every request; the submissions with the service's own
  checks and every decision appended; the reports through the three doors
  (the store, a merchant, the operator), the reporter kept from the
  merchant; the notices, the strikes and the enforcement policy that
  turns them into a suspension; suspensions by hand and by the policy;
  the terms versions and acceptances, a merchant paused without the one in
  force; the hash-chained audit log with `GET /v1/audit/verify`;
  `GET /v1/released` for the catalog. Tested on SQLite, MySQL and
  PostgreSQL.
- **One database layer for the services** (`Server/UltraStoreDb`,
  `ultrastore-db`): MySQL joins PostgreSQL as a production engine, SQLite
  stays for tests and development. The marketplace service runs on MySQL
  (decided 2026-11-11); the payment service takes the layer too and runs
  its tests on all three engines (`ULTRASTORE_PAY_TEST_MYSQL_URL`).

#### 2026-11-12 *0.1.13*
- **Subscriptions.** An app priced `monthly` or `yearly` is bought through
  Quick Checkout's recurring billing: the first payment at the price after
  the code, then the list price every month or year. The payment service
  (0.5.0) sets the paid period, re-issues the licence on each renewal
  Skrill reports with a later `valid_until` (the period plus the grace
  days Skrill retries in), numbers a receipt per payment, and hands the
  renewals to the admin backend as sales of their own. The store takes the
  re-issued token when it refreshes the catalog (`StoreEngine::SyncLicences`,
  the licence file with it); `ultrastore licences --sync <catalog.json>`
  does it by hand and shows a subscription's day; `ultrastore unsubscribe
  <catalog.json> <app-id>` ends one - no more charges, the licence until
  the paid period ends. An app checks the day after verifying its file:
  `Licence::ValidOn(today)`.
- **Refunds and chargebacks.** The operator refunds a payment through the
  service (`POST /v1/orders/{order}/refund` with the admin token, whole or
  in part, through Skrill's refund API); a chargeback reaches the service
  from Skrill's status report. When everything paid is reversed the
  licence is taken back: the service hands it out no more and refuses the
  app's downloads, and the store removes it from the registry and the
  app's folder at its next catalog refresh. `GET /v1/licences/{id}` tells
  an app that is online whether its licence stands; `GET /v1/reversals`
  is the feed of refunds and chargebacks for the admin backend. The
  service's database moves to schema 2 (a `payments` table) on its own.

#### 2026-11-11 *0.1.12*
- **Categories in the person's language.** The category chips, the pills on
  Discover, a card's and a row's category and the app page's breadcrumb
  showed the words the admin typed into the catalog ("graphics",
  "office"). Categories come from one fixed list now (audio, video,
  graphics, office, communication, internet, development, education,
  science, finance, security, games, system, utilities), each shown by its
  name in the person's language ("Grafik und Fotos", "グラフィック・写真"),
  in the list's order; the search finds an app by its category's name too.
  A catalog from before the list is read case-insensitively ("Office" files
  under office); an id a later list adds is kept and not shown, so this
  store still reads a newer catalog.
- **The header fits the window at its narrowest.** At the 900 px minimum
  the header ran past the window's edge even in English: Refresh and
  Settings were cut off. In less room it now takes its compact forms one at
  a time - Refresh as its icon, then the wordmark as the app icon, then
  Settings as a gear - as far as it has to and no further. The store
  measures what the header needs after each frame that laid it out (the
  buttons as wide as their texts, the search field at its least, 120 px)
  and goes back to the fuller form when the window is wide enough again, so
  it works for every language without a width guessed per language. The
  icon-only buttons keep their tooltips, which name them for a screen
  reader.
- **The Settings page's last English labels follow the language.** Its
  title, the Catalog and Servers headings, the Channel caption and its
  Stable choice, and the Save, Revert and Proxy settings buttons were
  plain literals, so they stayed English in a translated store. They go
  through `Tr` now: Settings, Save and Proxy settings show translated in
  every language of the standard set at once; Catalog, Channel, Stable,
  Servers and Revert are UltraStore's own texts, translated with the rest
  of its catalogue.
- **UltraStore is translated into the suite's 29 languages.** Every text the
  window shows goes through `Tr` now - the navigation, the filters, the
  buttons and badges, the facts and the information column, the download
  queue, the prices ("4.90 EUR / month", "(30-day trial)"), the code
  messages and the sizes - and `media/locale/<lang>/UltraStore.json` carries
  the store's own texts for ar, ca, cs, da, de, el, es, fi, fr, he, hi, hu,
  id, it, ja, ko, nb, nl, pl, pt, ro, ru, sv, th, tr, uk, vi, zh-Hans and
  zh-Hant (machine drafts, marked for review).
- **The core's messages are whole sentences in the person's language.** A
  refused install ("UltraVideo is a paid app: buy it first, then install"),
  a missing dependency, a catalog that does not verify, a failed download
  or a registry error was glued from English pieces; each is one `TrF`
  sentence with its names as placeholders, so a translation can order them
  as its grammar needs. The command line stays English (it runs before a
  language is loaded).
- **Dates and sizes follow the language.** A release date is the standard
  set's short month in the language's order ("22. Okt. 2026",
  "2026年10月22日") instead of "22 Oct 2026" everywhere; KB, MB and GB are the
  language's units ("12.3 Mo", "1.5 ГБ").
- **Fixed: Update all counted an update to buy by its English message.** An
  update outside a purchase is now told by the licence's terms, so the "to
  buy anew" count stays right in every language.
- **Fixed: a heading in another script.** The small upper-case headings
  (CATEGORY, PRICE, VERSION HISTORY) upper-cased ASCII letters only, so
  "Catégorie" came out "CATéGORIE"; they upper-case any letter now. A
  shortened summary or release note no longer cuts a character in two.
- **Counts take the language's plural forms.** The Update all summary
  ("3 apps updated, 1 failed"), the download queue's waiting and finished
  counts, the catalog's app and component counts and every trial length
  ("14-day free trial") are plural entries now, so Russian, Polish, Czech,
  Arabic and the rest say "21 день", "3 dni", not one form for every number.
- **A discount code has a word of its own.** The code field and a code
  without a discount used the suite's "Code", which several languages
  translate as program code; the store's entry is the discount or partner
  code.
- **Fixed: a longer translation covered the last header tab.** A
  fixed-width button widened for its text, but its row kept the width it
  measured first, so "Updates" in German slid under the search field and
  "Clear finished" ran off the Downloads panel. The framework now lays such
  a row out again at the next frame (UltraCanvas changelog), and the search
  field gives way down to 120 px.

#### 2026-11-11 *0.1.11*
- **The payment service runs on PostgreSQL in production**; SQLite is for
  tests and development only. `ULTRASTORE_PAY_DB` is a database URL, one
  database layer hides the two engines, and the tests run the whole
  purchase on both, PostgreSQL through a service container in CI.

#### 2026-11-11 *0.1.10*
- **Proxy settings** on the Settings page: the catalog, the downloads and
  the purchases go through the proxy every ULTRA OS application shares, and
  the button opens the dialog that sets it.

#### 2026-11-11 *0.1.9*
- The README and `Apps/UltraStore/keys/README.md` describe what a build
  now trusts: the production server as `ULTRASTORE_SERVERS`'s default and
  `publish.pub` as the compiled-in key, instead of saying neither exists.
- **Every text the window shows goes through UltraLocalisation.** The
  pages, the app page, the settings, the jobs' progress and messages are
  `Tr`, `TrF` and `TrN` sites, and `media/locale/en/UltraStore.json` is
  their English catalogue, so a translation reaches the store by dropping
  a `<lang>/UltraStore.json` beside it.
- **The shop design.** The window follows the canvas *UltraStore Shop
  Design* (2026-11-05): a white ground, ink text, the UltraStore blue as
  the one accent, Manrope over Inter, 20 px card corners, pill buttons and
  chips. A header with the wordmark, the sections as pills (Updates with
  its count), the search pill, Refresh and Settings replaces the sidebar.
  Discover shows the featured app as a hero, the categories as pills, *New
  and updated* as a numbered list, *Free essentials* as cards, the four
  reasons for the store and the partner / discount code; a search turns it
  into the results. Categories gets the filters on the left (the categories
  with their counts, All / Free / Paid, open source only, hide installed),
  the count and the sort order (newest release, name, price), the cards in
  a grid. The app page is the shop's: the breadcrumb, the facts as pills,
  what this machine downloads, the screenshots, *About*, *What's new* with
  the version history, *What it installs* with the sizes, the information
  column with the links, *More from* the publisher. Not taken from the
  design: *Sign in* (no accounts), the share and wish-list buttons, the
  footer's links, the *Runs on* filter.
- **`featured`.** An app the admin marks as featured (the catalog's new
  `featured` flag) is the Discover hero - the newest one this machine can
  install - and the featured apps are the *Editor's picks* row; without a
  pick the hero is the newest release.

#### 2026-11-10 *0.1.8*
- **The payment pages look like the product.** The checkout hand-off,
  the thank-you and cancel pages and the receipt share one frame: the
  ULTRA OS mark and the name at the top, the content on a card in the
  store's colours, a dark look where the browser asks for one. The
  receipt opens as a page from the store's *Receipt* button and stays
  text for a script. The stylesheet and the mark are served by the
  service itself.

#### 2026-10-28 *0.1.7*
- **After the purchase.** The licence carries the app's update period as
  the catalog had it when the order was paid, and the store holds to it:
  an update outside the purchase is refused, the card shows *Buy update*,
  *Update all* counts it as "to buy anew", the *Bought* badge names the
  terms. The licence reaches the app as `apps/<id>/licence.ulic`, written
  at install and at purchase, found and verified by the app with
  `FindLicenceFile` and `ReadLicenceFile` (`Purchase.h`); `ultrastore
  licence <app-id>` shows a purchase and checks the file. An order the
  store was closed in the middle of is remembered and picked up at the
  next start: paid meanwhile, the licence is kept; still open, the checkout
  opens again.
- **Buy through the payment service.** A catalog that names one
  (`payment_url`, `licence_key`) makes *Buy* ask it for the order with the
  code in force, open the checkout in the browser, wait for the payment
  (the download panel shows it; half an hour at most), verify the licence
  against the catalog's key and keep it in the registry; a bought app
  shows *Bought*, *Install* instead of *Buy*, its receipt number and a
  *Receipt* button, and its restricted package is fetched through the URL
  the service signs for the order, on every install and update. Without
  a payment service *Buy* still goes to the publisher's page. `ultrastore
  buy` and `licences` on the command line.

#### 2026-10-27 *0.1.6*
- **The payment service** (`Server/UltraStorePay`): a Skrill Quick Checkout
  session per purchase, priced from the signed catalog with the code in
  force; Skrill's status report verified (the signature, the amount, the
  currency) before an order is paid; the licence an app checks offline
  (Ed25519-signed), the numbered receipt, the signed ten-minute URLs for
  the packages of paid apps, and the sales for the admin backend's ledger.
  The store's *Buy* through it is the next step.

#### 2026-10-27 *0.1.5*
- The buttons that open a dialog or a page say what they do without a
  trailing ellipsis: *Buy*, not *Buy…*.

#### 2026-10-27 *0.1.4*
- **Discount and affiliate codes.** The catalog carries `codes`: what a code
  takes off (a percentage or an amount), the apps it applies to, its
  validity, and the partner it credits. A code typed on Discover, or
  arriving with an `ultrastore://code/<CODE>` link from a partner's QR code
  or page (the store registers the scheme; a second start hands the link to
  the running copy), is checked against the catalog and kept in force for
  30 days: the prices show what it takes off ("23.92 EUR (was 29.90)"), the
  details page names it, Settings shows it and forgets it. `ultrastore code
  [<CODE> | clear]` does the same from the command line.
  `ultrastore://app/<id>?code=<CODE>` opens an app's details with the code.

#### 2026-10-27 *0.1.3*
- **`ParseComponent` / `SerializeComponent`** (Catalog.h): one component as
  the catalog writes it, for the admin backend's import and export - what
  `ultrastoreadmin` keeps is what the store reads.
- **Key rotation through the catalog (schema 2).** The catalog carries
  `trusted_keys`, the public keys that may sign the catalogs after it;
  `CatalogClient` keeps the last accepted catalog's list in its cache and
  verifies the next one against the compiled-in keys, the ones added in the
  settings and that list (`KeysTrustedNow()`). A new key is announced by a
  catalog the old key signed and accepted from then on, before the store
  binary that carries it ships; a key no accepted catalog announced is
  refused whatever the catalog it signs claims, a catalog cannot drop a
  compiled-in key, and a schema 1 catalog announces nothing. The Settings
  page says how many keys the catalog announces.

#### 2026-10-26 *0.1.2*
- **The window.** `ultrastore` started plainly opens it: a sidebar with
  Discover, Categories, Installed, Updates and Settings, the download queue
  in a collapsible panel along the bottom, a status line. Discover searches
  the catalog and shows every app as a card with its icon, summary and state
  (installed version, update available, not for this system, price) and the
  action that fits: Install (or Try for a paid app with a trial, and Buy…
  to the publisher's page until payment lands), Open, Update, Remove,
  Details. Categories filters the same cards with a chip per category.
  Installed lists the apps, the runtimes and libraries under them, and the
  clean-up. Updates lists what has a newer release, one by one or all at
  once, with the count on the sidebar. Details shows one app whole: the
  badges (price, age rating, open source, needs an account, update period,
  deprecated or withdrawn, translated automatically), the description, the
  screenshots, the release's notes and what it needs, the links. Settings
  holds the channel, the texts' language, the servers, the keys trusted
  beside the compiled-in ones, fetch-at-start, and what the store knows
  about the machine, its folder and the catalog. Every operation runs
  through the core on one worker thread at a time; each is a row of the
  Downloads panel with a progress bar, Pause / Resume and Cancel.
- **Shown or hidden as the admin backend says** (`StoreQuery`): a listed app
  always, an unlisted one by its exact id, a hidden or withdrawn one only
  when installed; an installed app always, for its update and removal.
- **Settings in the framework's place** (`StoreSettings`,
  `UltraCanvasAppSettings("UltraStore")`): channel, language, servers,
  additional trusted keys, the window's size and the panel's fold; the
  command line and the window read the same file.
- **Compiled-in keys and servers.** Every `Apps/UltraStore/keys/*.pub` and
  the CMake variable `ULTRASTORE_SERVERS` reach the program through the
  generated `UltraStoreBuiltin.h`; both are empty until the admin backend
  publishes the first catalog, and Discover says so.
- **Pictures from the catalog** (`AssetCache`): icons and screenshots,
  relative to the catalog's URL, fetched once into `cache/assets/` and shown
  from there offline.
- **`--catalog <file>`, `--root <dir>`, `--channel beta`** open the window
  on a local catalog (unverified), a store folder of one's own, a channel.
- One copy per user (a second start brings the window forward); a GUI
  program on Windows with `ultrastore.com` beside it for the prompt; the
  freedesktop entry and the icon on Linux. `cli/main.cpp` became
  `cli/Commands.cpp` (`UltraStore::Cli::Run`), `ui/main.cpp` decides between
  the window and a command. `FormatBytes` moved to the core.

#### 2026-10-25 *0.1.1*
- **UltraInstaller: install, update, remove.** The store now does what it
  planned. `Downloader` streams a package through UltraNet into
  `downloads/<sha256>.<format>`, resumes a partial file with a Range request,
  checks the catalog's SHA-256 and deletes what does not match; `SqliteRegistry`
  remembers every installed version on UltraDatabase in `registry.sqlite`
  (one row per app or component version, the app's current one marked, the
  exact dependencies it was installed with); `ArchiveInstaller` unpacks zip,
  7z and tar.* through VirtualFS - and copies an AppImage - into
  `apps/<id>/<version>` or `components/<id>/<version>`, staged beside the
  destination and renamed into place so a failure leaves nothing half
  installed, makes the entry executable and points `apps/<id>/current` at
  it; its garbage collector removes the app versions and components no
  current app needs. `StoreEngine` ties them together for the command line
  and the window alike. New commands: `ultrastore install <catalog> <app>`,
  `update <catalog> [<app>]`, `remove <app>`, `installed`, `gc`, each with
  `--root <dir>`. Tests run the whole path against a local HTTP server; the
  Linux CI legs install libarchive so they run rather than skip.

#### 2026-10-24 *0.1.0*
- **The store's core and command line.** `Apps/UltraStore` begins with
  `UltraStoreCore`, a static library (`ultrastore_core`) that knows the
  machine (`PlatformInfo`: os, processor, OS version, glibc, distribution,
  Rosetta), reads and writes the signed catalog (`Catalog`: apps and the
  runtime / library components they run on, releases with a package per
  target, exact-version dependencies, the admin backend's settings - minimum
  OS version per package, pricing, update period, visibility, lifecycle and
  flags), checks the catalog's Ed25519 signature and the packages' SHA-256
  (`Verifier`, UltraCrypt with libsodium), picks the package for the machine
  and lays out the install plan with the shared components first and the
  installed ones skipped (`PackageResolver`), and fetches the catalog from the
  first server that answers, verified, refused when older than the one seen,
  cached for offline use (`CatalogClient`, UltraNet). The `ultrastore`
  program drives it from the terminal: `platform`, `list`, `resolve`,
  `verify`, `fetch`, `keygen`, `pubkey`, `sign`, `sha256`. The target
  requires libsodium and SQLite and stops the configure without them
  (`-DBUILD_ULTRASTORE=OFF` leaves it out). Tests under `Tests/UltraStore`
  (`ULTRACANVAS_BUILD_ULTRASTORE_TESTS`), run by CI. The design is
  `Docs/UltraStore/README.md`.
