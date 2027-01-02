#### 2027-01-02 *0.1.33*
- **A lost connection is explained in the system's language** when an upload
  fails, no longer in the network library's English.

#### 2026-12-31 *0.1.32*
- **`ultrastoreadmin web-site` builds the HTML web store from a catalog somebody published**, as a site of its own: the UltraStore portal's catalog as an UltraSite
  store beside its Django pages. The catalog's signature and age are checked as the store does it, the pages are hidden from search engines unless `--index`, an
  unchanged catalog writes nothing, and a folder with other files in it is refused. The server's part is one nginx file (`ultrasite-nginx.conf`).
- **The HTML web store has a page for each publisher**, a row for each category on *Discover*, other publishers' apps of the category on an app's page, and links to
  the marketplace for *Sign in*, the reviews and *Report a problem* when `market.url` is set.
- **The HTML web store has the design of the portal**: the same widths, header, featured app, cards, category lists with a price and an order, an app's page with its
  facts beside the text, the reviews, the invitations to publish and to advertise. A price and an order need no reload; without a script the price is a page.
  `web-site --market reviews,ads,affiliates` names what the marketplace has beside its shops, `--dark` adds the dark look.
- Fixed: a catalog that names its pictures by their full address, as the portal's does, gave a web store without pictures (`/https://...`).
- The start page no longer moves while its screenshot loads, for a catalog that does not say the picture's height.
- `upload` sends a web store's pages after the stylesheet and the pictures they name.
- `scripts/compare_web_stores.mjs` measures the two web stores the same way, page by page, on a phone and on a desktop.

#### 2026-12-31 *0.1.31*
- **The HTML web store shows an app's rating**, on its card and its page and as `aggregateRating` in the page's structured data, without which Google shows no
  stars for an app. The figures are the marketplace's: they come with its app object (`GET /v1/apps/<id>`, `app import`). There is no field and no command to
  type one, and an app nobody reviewed has neither stars nor a claim of them. With `market.url` set the stars lead to the reviews.
- The structured data names an app's category as Google does (`UtilitiesApplication`, `DesignApplication`, ...); the store's own names were none it knows.

#### 2026-12-29 *0.1.30*
- The setting `account.url` is gone, and a published catalog names no account
  service (`account_url`): the store signs in with the UltraAccount.

#### 2026-12-28 *0.1.29*
- **It warns when something waits for you at the UltraStore portal**: ads to
  confirm, releases of apps, new products of the shops, publishers and
  affiliates who applied, problems reported. Sign in with your operator
  account; a banner above every page then says how many wait and how long, the
  number stands beside *Waiting for you* in the sidebar, and what comes while
  the program runs is told as a desktop notification.
- **Waiting for you** lists the entries, the longest waiting first. *Open*
  shows the portal's page in your browser, where you decide. The page also says
  when advertising is switched on and no advertising policy is in force.

#### 2026-12-16 *0.1.28*
- The charts' *No sale yet.* is the size of the text around it (a
  framework change: the chart's empty-state message takes the theme's
  font; `Docs/UltraCanvas/CHANGELOG.md`).
- **The text was a third too large, and followed no font setting**, as the
  store's was (UltraStore's changelog, the same change). The design's sizes
  are CSS pixels - a 14 px body, 13 px on buttons and in tables, a 24 px
  heading - and they were handed to the text engine as points: 14 pt is
  18.7 px, larger than the fields, the lists and the sidebar in the same
  window, which take their size from the theme, and neither the desktop's
  font size nor its text scale reached it. A size is now the design's
  pixels made the theme's points (`Theme::Pt`, `AdminTheme.h`): the
  design's body is the theme's `Body` and each other size keeps its
  proportion to it. The labels and buttons are in the theme's interface
  font, as the fields beside them always were (they were Inter, whatever
  the desktop's font); the headings stay in Manrope. A change of the
  desktop's font, its size or the text scale re-sets every text of the
  open window.
- **The window keeps the design's proportions at any text size**, as the
  store's now does. Its lengths were fixed pixels - 34 px fields, 180 px
  labels, the table's columns, the dashboard's tiles - whatever the size
  of the text in them. Every length is now the design's pixels at the same
  unit as the text (`Theme::Unit`, `Theme::Px`), the window opens at the
  design's size at that unit (never larger than the screen), and a change
  of the desktop's font size or text scale builds the open window again at
  the new one: the page that was open is shown, and an app's form keeps
  its unsaved edits. A text typed into another page's fields is lost in
  that rebuild; while a job runs it waits for the job's end.

#### 2026-12-16 *0.1.27*
- **The two texts that were English in every language are translated.**

#### 2026-12-12 *0.1.26*
- **A dark look.** Under a dark desktop, or with Settings > Display > Theme
  set to Dark, the store admin kept its white cards, pale rows and black
  sidebar icons next to dark controls. Its pages, cards, tables' rows,
  status line, buttons, the two charts (bars, grid, axes and labels) and the
  sidebar's line icons now take the theme's colours under a dark look, and
  the whole window changes at once when the look does. The light look is
  unchanged.

#### 2026-12-12 *0.1.25*
- **A theme of its own: System, Light or Dark.** Settings > Display > Theme. System follows the desktop, Light and Dark hold for UltraStoreAdmin alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-07 *0.1.24*
- **The pictures are published as WebP and AVIF only, at the sizes the web store shows them.** `publish` no longer copies the PNG or JPEG an icon or a screenshot was imported from: the catalog's `icon` and `screenshots` name the largest WebP, and the variants carry their height. The sizes follow the HTML store's slots - an icon at 64, 72, 112, 128, 144, 224 and 256 px, a screenshot at the widths its shape needs in the app page's 352 px strip (1x and 2x) and at 1120, 1280 and 1920 px for the detail view - and every picture is fitted into a largest size: **1920 x 1440 for a screenshot**, 256 x 256 for an icon. Pictures imported before are written again from their originals at the next `publish` (the report says how many).
- **The detail view.** In the HTML store a screenshot links to its largest WebP; with script, a click opens it in a viewer at the window's size (the browser picks the file), with the arrow keys, a swipe and buttons to step through the app's screenshots, and Escape or a click beside the picture to close it. The `<img>` of every picture is now the WebP at its slot's size, and the `srcset`s list every width with `sizes`, so a phone fetches the small file and a 2x screen the large one. The WebAssembly store's shadow pages show the WebP too, and their screenshots link to the largest.
- **The viewer's words in every language.** Its *Previous* and *Next* are in the standard set now, translated in all 30 languages (the demo app shares them), and *Close* was already there. The HTML store's words fall back from a regional language to its parent, as the applications do: a `pt-BR` page takes Portuguese for what Brazilian Portuguese does not say differently, where it showed English before.
- **The browser test's store has screenshots again** (`Apps/UltraStore/web/test/fixture`, made anew with `make-fixture.sh`): UltraVideo, UltraPaint and UltraMail with their sizes and detail views, so the tests cover the screenshot strip and the detail link.

#### 2026-12-05 *0.1.23*
- **The payment service and the marketplace service are removed from the repository** (`Server/UltraStorePay`, `Server/UltraStoreMarket`, 2026-12-04): the UltraStore portal sells and keeps its own sales, and a publisher works in its developer console. The parts of this program that spoke to them are removed too: `sale sync` and the window's two *Sync sales* buttons, the `market` commands (`apply`, `application`, `profile`, `standing`, `submit`, `upload`, `submissions`, `withdraw`, `notices`, `ack`, `terms`, `reports`), the window's *Marketplace* page and the notices banner, and the settings `payment.token`, `market.merchant_id`, `market.key` and `market.application_id` (a value left in `admin.sqlite` is ignored). `market.url` stays: it is published as the catalog's `market_url`, where the store's app page reports a problem. A store of one's own - the catalog, the keys, the packages, the publish, the upload, the partners' ledger by hand - works as before.

#### 2026-11-29 *0.1.22*
- **`web.navigation`.** `swap` gives the HTML web store the swap
  navigation: in Firefox and Safari a click swaps the next page in place
  instead of loading it. The store's install module starts again on
  every swapped page.

#### 2026-11-26 *0.1.21*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-20 *0.1.20*
- **The packages into the operator's package store**: `market submit` and the Marketplace page's *Submit* upload each package of the app from this store's `packages/` folder right after the submission, when the operator keeps a package store (the `packages` check says *waiting*); `market upload <submission> <app-id>` sends them again. The submission names each package's format and access, so the operator's publish lays it out under `packages/` or `restricted/`.

#### 2026-11-19 *0.1.19*
- **`account.url`**: the account service the store signs in to (`Server/UltraStoreAccount`), written into the catalog as `account_url` by `publish`; unset, the store shows no *Sign in*.
- **A shop asked for from here** (`market apply <name> --contact <c> [--email] [--website] [--description]`): the application signed with this backend's key, its id and secret kept in `market.application_id` and `market.application_secret`; `market application` asks what became of it and sets `market.merchant_id` once the operator approved. **The profile the merchant edits itself** (`market profile [--name] [--contact] [--website] [--description]`), and the key rotated signed with the old one (`--rotate-key <id>`, then `market.key`). The window's *Marketplace* page (the design's `AdminMarketplace`): *Apply for a shop* and *Check the application* without a merchant id, *Your shop's profile* with one.

#### 2026-11-19 *0.1.18*
- **The suggested entry of a Linux package is its launcher.** For an archive
  laid out like the suite package - `<dir>/<name>`, the script that puts
  `<dir>/lib/` on the library path, beside `<dir>/bin/<name>` - `package
  add` and `package entries` suggested `bin/<name>`, the executable, which
  started alone does not find `lib/`: the store then installed an app that
  did not start. `SuggestEntry` now takes `<dir>/<name>` when
  `<dir>/bin/<name>` is in the same archive, before the bin/ rule.

#### 2026-11-17 *0.1.17*
- **The web store as HTML + JavaScript.** Publish lays the web store beside
  the catalog as complete, styled pages written through UltraSite
  (`core/WebStoreHtml.h`).
  - **Pages.** Discover, the categories with their free and paid lists,
    each category and each app, all after the store's design with a dark
    look.
  - **Languages.** The same pages are written in every language of the
    apps' texts. The words come from the store's own translations, and a
    language switcher joins the trees.
  - **Search and actions.** A search box, and *Install* / *Try* / *Buy* as
    `ultrastore://` links with the store's download beside them.
  - **Size.** Discover is about 11 KB compressed on a first visit, its
    pictures aside.
- **The new setting `web.output`** chooses the web store: `html`, `wasm`
  (the WebAssembly store from `web.site_dir`, as before) or `off`.
  - Unset, a store with `web.site_dir` keeps the WebAssembly store, and
    any other now gets the HTML one.
  - Nothing else in the publish folder is touched.
  - A missing picture or a page over its budget is a warning in the
    report, never a failed publish.
  - The report names the output (`webOutput`) and the languages
    (`webLanguages`).

#### 2026-11-14 *0.1.16*
- **A picture's web sizes at import** (`ImportMediaVariants`): `app media` and the form's picture buttons write the icon at 64, 128 and 256 px and a screenshot at 560 and 1120 px wide beside the original, as AVIF and WebP, never above the original, and keep them with the picture in the component (`icon_variants`, `screenshot_variants`); a format this machine cannot write is a warning. Budgets (12 KB for an icon at 256 px, 120 KB for a screenshot at 1120 px) are warned about at import, and `publish` copies the variants and lists the files over budget.
- **Publish lays the web store beside the catalog** when the setting `web.site_dir` names the web store build's `site/` folder (`WebSite.h`): an HTML shadow page for Discover, the categories, each category and each app, the module, the runtime's loader with its extension lookup, and the runtime under `runtime/<hash>/`. New settings `web.site_dir` and `web.store_download_url`; `store.contact` reaches the web store's footer too.

#### 2026-11-14 *0.1.15*
- **The Apps and components page** (the design's `AdminApps` artboard): the
  table of every record with its pricing, visibility, latest release, the
  languages its texts cover and its state against the last publish -
  published, changed since, new and unpublished, deprecated with its
  successor, withdrawn, featured - filtered by chips and searched by name
  or id; *Open* shows the form. The sidebar keeps the per-app items.
- **The Overview's revenue tile** names every currency with its own change
  against the 30 days before, since nothing is converted; the figure on the
  tile is the currency with the most sales.
- **The Finance page** (the design's `AdminFinance` artboard, on
  `Finance.h`): the books from the ledger for a period - all time, a year,
  a month - as the statement by currency (paid, given back, the partners'
  credits, net to the store), net by month as a bar chart in the main
  currency, revenue by app, the partners with what they earned, what a
  reversal took back, what was paid out and what they are owed, and the
  refunds and chargebacks of the period; *Statement CSV* writes the period
  for the books. The same from the command line: `finance report`,
  `finance periods`, `finance statement [-o <file.csv>]`.
- **Refunds and chargebacks in the ledger.** `sale sync` (the window's
  *Sync sales* too) pulls the payment service's reversals
  (`GET /v1/reversals`) once each, the sequence kept in
  `payment.reversals_seq`; `sale reversal` records one by hand;
  `sale reversals` lists them. A reversal takes the partners' credits back
  in the proportion of the amount reversed, never more than the sale
  credited, so a partner keeps no credit on money the store gave back.
- **Payouts.** `affiliate payout <id> <amount> <currency>` and the Finance
  page's *Record payout* record what was paid to a partner; `affiliate
  report` and the page say what is still owed: earned, less taken back,
  less paid out. `admin.sqlite` schema 5: the `reversals` and `payouts`
  tables; an older database is upgraded on opening.
- **The Overview is the design's dashboard.** The last 30 days as tiles -
  what the buyers paid against the 30 days before, the paid orders and how
  many carried a code, the apps with how many lack a release or changed
  since the last publish, what the partners are owed - then what was paid
  per week as a bar chart over twelve weeks, the top apps of the 30 days
  with their share, the latest sales, the last publish with the warnings
  the next one would raise, the apps lacking texts in the target languages
  (a button opens the one with the most missing), and the signing keys.
  `Finance.h` gains a date-range period (`YYYY-MM-DD..YYYY-MM-DD`), the
  weeks (`WeeklyFinance`) and the date helpers behind it; the database
  tells when each component was last written (`ComponentUpdates`).

#### 2026-11-12 *0.1.14*
- Every text of the window goes through `Tr`
  (`media/locale/<lang>/UltraStoreAdmin.json`), sentences with values as
  `TrF`, so the admin backend shows in the desktop's language once a
  catalogue has them.

#### 2026-11-12 *0.1.13*
- **The marketplace call speaks PUT.** `Market.h`'s HTTP call (shared with
  the operator's client, `Apps/UltraStoreOperator`) sends a PUT with a
  JSON body the way it sends a POST; nothing the merchant backend does
  changes.

#### 2026-11-12 *0.1.12*
- `publish` writes the marketplace service's URL (the setting
  `market.url`) into the catalog as `market_url`, so a store reading a
  merchant's own catalog can report a problem to the operator too.

#### 2026-11-12 *0.1.11*
- **The marketplace.** The merchant's side of the operator's marketplace
  service (`Market.h`; `Server/UltraStoreMarket`): `market submit <app-id>`
  sends a release to the review, the app's component object signed with
  this backend's key, every request signed the way the service verifies
  it; `market notices` and `ack`, `market terms` and `terms accept`,
  `market standing`, `market submissions`, `withdraw`, `market reports`.
  The settings `market.url`, `market.merchant_id` and `market.key`. The
  window's *Marketplace* page does the same, and the operator's
  unacknowledged notices show as a banner above every page until
  acknowledged.

#### 2026-11-12 *0.1.10*
- **`sale sync` records a subscription's renewals.** The payment service
  names each payment (`reference`: the order for the sale, the order and
  the payment for a renewal), and the sync records a renewal as a sale of
  its own with the partner's credit, instead of skipping it as the order
  already recorded.

#### 2026-11-11 *0.1.9*
- **Categories from the store's fixed list.** The form offers the store's
  categories as chips to pick (Music and audio, Video, Graphics and photos,
  Office, ...) instead of free words typed into a field, and
  `PutComponent` and `app set <id> categories` refuse a word that is not on
  the list, naming the list - the store names each category in the buyer's
  language, which it cannot do for a word it does not know. A component
  saved before keeps loading; its old words are not offered and a save keeps
  only the list's.

#### 2026-11-11 *0.1.8*
- **The join and retired pages in the page frame.** The partner join page
  and the pages a withdrawn code or a closed invitation leave behind wear
  the frame the code landing page and the payment service's pages have
  (`PageFrame.h`): the ULTRA OS mark, the store's colours, a dark look where
  the browser asks for one, instead of their own plain stylesheet.

#### 2026-11-11 *0.1.7*
- **Featured.** An app can be marked as featured - the form's checkbox, or
  `app set <id> featured true` - and the catalog carries it as `featured`:
  the store shows the newest featured app as its Discover hero and the
  featured apps as *Editor's picks*.
- **The join QR code's link opened nothing.** `publish` now writes a page
  per partner as `join/<affiliate>/index.html`, behind
  `<catalog base>/join/<affiliate>`: who invites, what a partner earns, the
  recruiter's contact when they gave one, the partner id to name when
  signing up so the recruiter is credited, and the store's contact to sign
  up with - the new setting `store.contact`, on the Settings page and
  `settings set store.contact <address>`.
- **A stale page no longer outlives its code or partner.** The uploader
  never deletes on the server, so a page once published stayed reachable
  after its code was switched off or its partner left. `admin.sqlite` now
  remembers every page ever published (`published_pages`, schema 4), and
  each publish writes one for every entry: a code out of the catalog, a
  partner switched off, and a code or a partner removed outright get a
  page that says so (*no longer valid*, *this invitation is closed*),
  which the next upload puts in place of the old one. The publish report,
  in the window and on the command line, counts the code pages, the join
  pages and these retired pages.
- **The shop design's look.** The window wears the store's tokens - a
  white ground, ink text, the UltraStore blue as the one accent, Manrope
  headings over Inter, rounded surfaces, pill buttons - at the denser
  sizes its forms need (`AdminTheme.h`).

#### 2026-11-10 *0.1.6*
- **The partner landing pages** (`go/<CODE>/`) have the look of the
  payment service's pages: the same stylesheet, the ULTRA OS mark at the
  top, a dark look where the browser asks for one. Publish copies the mark
  from the framework's media folder into the publish folder's `media/`.

#### 2026-11-01 *0.1.5*
- **A code's QR link opened nothing.** The QR code and `code link` give
  `<catalog base>/go/<CODE>`, but `publish` wrote the landing page as
  `go/<CODE>.html`, which a static web server does not serve for that URL
  without a rewrite rule. The page is now `go/<CODE>/index.html`, which
  every web server serves for `go/<CODE>` as it is.

#### 2026-10-28 *0.1.4*
- **`sale sync`** and the window's *Sync sales*: the paid orders pulled
  from the payment service and recorded once each in the ledger, with the
  partners' credits; the `payment.url`, `payment.licence_key` and
  `payment.token` settings, the first two published in the catalog so
  every store finds the service and its licence key.
- **Publish warns about a restricted package on an app with a trial**:
  *Try* installs the same package and would fail without a licence, so
  the package of an app with a trial stays public.

#### 2026-10-27 *0.1.3*
- The buttons that open a dialog say what they do without a trailing
  ellipsis: *Choose*, *Export .pub*, *Add release*, *Add package*, *Add
  screenshot*, *QR*, *Join QR*.

#### 2026-10-27 *0.1.2*
- **Affiliates and codes.** Partners with a share of each sale made with
  their codes; two tiers and no more: a partner recruited by another names
  the recruiter, who earns a recruit share of the recruit's sales, once,
  one level up. Codes (a partner's, or a plain discount) with what they take
  off, the apps and the validity, in the catalog with the next publish and
  a landing page each under `go/`; QR codes as SVG for a code's link and a
  partner's join link. A sales ledger recorded by hand until the payment
  service reports sales, with what each sale credits, and a report of what
  every partner is owed. `affiliate`, `code` and `sale` on the command
  line; the *Affiliates and codes* page in the window.
- `app import` reads the backend's own export again: a package that has no
  URL yet (its file is in the package store) no longer refuses the import.

#### 2026-10-27 *0.1.1*
- **The window.** `ultrastoreadmin` started plainly (or with `--store <dir>`
  alone) opens the admin window: the store's pages and every app, runtime
  and library in a sidebar; the form of one with every setting the catalog
  carries - identity, visibility and lifecycle, age rating, the monetary
  model with price, currency and trial, the free update period, the texts
  per language with *Translate the missing languages* through UltraAI and
  the machine ones marked, the icon and screenshots copied into the media
  folder, the releases newest first with their packages and inline editors
  for a new release and a new package (the build into the package store,
  the entry suggested from the archive); Publish with *Check* listing the
  warnings and the report; the keys with export and retire; the settings
  and the publishers. The commands moved to `cli/Commands.cpp`
  (`Cli::Run`), the store's folders and the media import to the core
  (`AdminStore`, `ImportMedia`, `DefaultAdminStoreDir`). One copy per
  user; the app icon and a desktop file.
- **The catalog announces the active keys.** Every publish writes a schema 2
  catalog with `trusted_keys`, every key not retired: `key new`, one publish
  with the old key, then publishing with the new one rotates the signing
  key without a new store binary; `key retire` drops a key from the list.
- **Upload to the host.** `ultrastoreadmin upload <outdir>` and the
  Publish page's *Upload* send the publish folder to the server over what
  UltraNet speaks - SFTP with a password or a key file, FTPS, FTP, or
  HTTPS with one PUT per file - what changed since the last upload to that
  server only (`upload-state.json` keeps each file's hash per target), the
  packages and the media first, the signature, and `catalog.json` last, so
  a store fetching in between sees the old catalog whole or the new one
  whole; an upload that broke off goes on from where it stopped. Settings
  `upload.url`, `upload.user`, `upload.key_file`; the password is never
  kept.

#### 2026-10-27 *0.1.0*
- **UltraStoreAdmin: the store's admin backend, core and command line.** The
  apps, runtimes and libraries with every setting the catalog carries
  (`ultrastoreadmin app import <component.json>`, `app set`, `app text`,
  `release add`, `package add`), kept in an UltraDatabase file as the
  catalog's own component objects, so what the backend keeps is by
  construction what the store reads; the publishers; the files behind the
  packages copied into a package store under their SHA-256, size and hash
  measured, the entry to start suggested from the archive's listing; the
  signing key generated on the machine and its seed sealed with a passphrase
  (Argon2id, XChaCha20-Poly1305) in the database, the public half exported
  for `Apps/UltraStore/keys/`; the texts translated with UltraAI into every
  official language and marked `machine_translated`; the catalog built with
  the next sequence, the packages laid out as `packages/` (free) and
  `restricted/` (paid, the access scheme), the media beside it, signed, and
  verified with the store's own verifier before it is called published.
  Design: `Docs/UltraStoreAdmin/README.md`.
