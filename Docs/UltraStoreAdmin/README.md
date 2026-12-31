# UltraStoreAdmin

The store's admin backend: the program the people who publish run. It keeps
the apps, runtimes and libraries with every setting the catalog carries,
the publishers, the files behind the packages and the signing key; it
translates the texts into every official language; and it generates the
catalog, signs it and lays it out for the web server - verified with the
store's own verifier before anything is called published. One program,
`ultrastoreadmin`: the window when started plainly, the commands when given
one.

> **2026-12-04: the parts that spoke to the two earlier services are
> removed** - `sale sync` and the window's *Sync sales* (the payment
> service, `Server/UltraStorePay`), the `market` commands, the window's
> *Marketplace* page and the notices banner (the marketplace service,
> `Server/UltraStoreMarket`). The UltraStore portal
> ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md))
> sells and keeps its own sales, and a publisher works on its pages. What
> stays here is a store of one's own: the catalog, the keys, the packages,
> the publish and the upload, the partners' ledger kept by hand.
> *2026-12-27:* one thing speaks to the portal again: the page *Waiting for
> you* warns the operator of what waits there (*What waits at the portal*).

This page is the design and the record of the decisions behind it. The
store itself is [`Docs/UltraStore/README.md`](../UltraStore/README.md).

## Decisions

| Question | Decision |
|---|---|
| Where do the apps and their settings live? | **In one UltraDatabase (SQLite) file, `admin.sqlite`**, each app or component kept whole as the JSON object the catalog writes (`Catalog.h`'s `SerializeComponent`), beside the columns the lists need. The catalog's component object *is* the settings record, so what the backend keeps is by construction what the store reads, and a setting the catalog grows is kept without a schema change. What is queried on its own - the files behind the packages, the keys, the settings - is a table. |
| Where do the packages live? | **In the package store under their hash**, `<store>/packages/<sha256>.<format>`: the admin names a build, the backend copies it, measures size and SHA-256 and suggests the entry from the archive's listing. Two releases that ship the same bytes share one file. |
| Where is the signing key? | **Generated on the publishing machine, its seed sealed in the database** with a passphrase: Argon2id derives the key, XChaCha20-Poly1305 seals the 32-byte seed with the cost and the salt in the authenticated header (UltraPassword's vault scheme, through UltraCrypt). The seed is in memory for the moment of signing. The public half is exported as a `.pub` file for `Apps/UltraStore/keys/`. A second machine means a second key, which the store trusts beside the first; a key is retired here and dropped from the store's next release. Every publish lists the active keys in the catalog's `trusted_keys` (schema 2), so a new key is announced by the first publish after `key new` and signs from the next one on, and the stores that saw that catalog accept it before the binary that carries it ships; a retired key drops out of the list. |
| How is the packages server reached? (the store's open question) | **By what the catalog says, with the paid packages behind the server.** The publish folder has `packages/` for the packages of free apps - plain files, fetched by URL, which is what a signed catalog needs and no more - and `restricted/` for the packages of paid apps. The web server serves `packages/` and `media/` to everyone and `restricted/` to nobody directly: a buyer's store gets a **short-lived signed URL** for a restricted file from the payment service (the payment milestone), the way the other stores do it (a CDN with signed URLs per user and download, tokens that expire). No bearer token in the binary: there is nothing to leak, and a leaked signed URL dies in minutes. The catalog itself, the media and the free packages are public and need no secret. |
| How do the files reach the server? | **`upload`, from the publish folder, over what UltraNet speaks**: SFTP (a password or a key file), FTPS, FTP, or HTTPS with one PUT per file (a WebDAV folder). What changed since the last upload to that server goes up - `upload-state.json` in the store folder keeps each file's SHA-256 per target - the packages and the media first, the signature, and `catalog.json` last, so a store fetching in between sees the old catalog whole or the new one whole. An upload that breaks off goes on from where it stopped. A file gone from the folder is named, not deleted on the server: a store half-way through a download needs it. The publish folder can still be the server's document root, or be copied by other means. |
| Affiliates and codes | **Two tiers, no more.** A partner has codes (in the catalog, with what they take off) and a share of each sale made with them; a partner recruited by another names the recruiter, who earns a recruit share of the recruit's sales, once, one level up - the recruiter's recruiter nothing; a partner may use their own code. The shares, the contact and who recruited whom stay in `admin.sqlite`; the catalog carries only the codes. Sales are recorded by hand until the payment service reports them, and `affiliate report` says what each partner is owed. QR codes encode `<catalog base>/go/<CODE>` and `<catalog base>/join/<affiliate>`, both pages the publish folder carries (`go/<CODE>/index.html`, `join/<affiliate>/index.html`). The store's README, *Affiliates and codes*. |
| Translations | **UltraAI**, the `ITranslator` of the module, with the provider the settings name (`ai.provider`: `qwen`, `llama-cpp`, a configured endpoint; empty follows the routing policy, local first). The creator writes at least one language; `translate` fills every language of `texts.languages` (the official languages, by default) the component lacks, from its `source_language`, and lists them under `machine_translated`. A text a person wrote is never overwritten; a machine one is redone on `--redo`. |
| What waits for the operator? | **The program warns, the portal decides** (2026-12-27). An operator signs in with the account they have at the portal; every five minutes the program asks what waits - ads to confirm, releases of apps, new products, publishers and affiliates who applied, problems reported - and warns with a banner above every page, the number in the sidebar and a desktop notification. Each entry opens the portal's page in the browser: a release or a refusal needs what the portal shows about it, and stays in its audit log. |
| Which languages? | The EU's 24 official languages, the EFTA countries' and the UK's, then the other markets the apps ship to (Ukrainian, Turkish, Serbian, Russian, Arabic, Hebrew, Hindi, Indonesian, Japanese, Korean, Thai, Vietnamese, Chinese simplified and traditional, Brazilian Portuguese): `Translation.cpp`, narrowed or widened by the setting. |

> **Affiliates: where this stands (2026-12-26).** The partners, the two
> tiers and the ledger described here are what this tool does, and they are
> the earlier scheme. **UltraAffiliates** has taken its place and is built
> ([the portal's README, *Affiliates*](../../Server/UltraStorePortal/README.md#affiliates);
> the application a person uses it with: [UltraAffiliates](../UltraAffiliates/README.md);
> the design:
> [`Docs/Research/UltraAffiliatesDesignProposal.md`](../Research/UltraAffiliatesDesignProposal.md))
> for every shop: run by the operator in the store portal
> (`Server/UltraStorePortal`, which replaces this tool), free for the
> merchant, 5 % of every affiliate sale from the store's fee plus a boost
> the merchant may add, and a superaffiliate in place of the recruit share.
> A merchant keeps no partner list and no ledger of its own there. Nothing
> here is migrated: the portal kept no compatibility with this tool. The
> store keeps a code for 90 days now (it was 30).

## The pieces

```
Apps/UltraStoreAdmin/
  core/                          UltraStoreAdminCore (static), on UltraStoreCore, UltraDatabase, UltraCrypt, UltraAI
    AdminDatabase.h/.cpp         admin.sqlite: settings, publishers, components (whole), package files, keys, the pages ever published, the sequence
    KeyVault.h/.cpp              the seed sealed with the passphrase; a new pair
    PackageStore.h/.cpp          a build into the package store under its hash; the archive's listing; the entry; a picture with its web sizes
    CatalogPublisher.h/.cpp      the catalog from the database, laid out, signed, verified; the publish folder
    PortalQueue.h/.cpp           what waits for the operator at the portal: the sign-in, the list, what is new in it, portal.json
    WebSite.h/.cpp               the web store's site in the publish folder: the HTML shadow pages, the module, the runtime under its hash
    WebStoreHtml.h/.cpp          the web store as HTML + JavaScript, built with UltraSite
    CatalogSite.h/.cpp           that store as a site of its own, from a catalog somebody published: fetched, verified, built when it changed
    Translation.h/.cpp           the official languages; TranslateComponent over an ITextTranslator; the UltraAI one
    Uploader.h/.cpp              the publish folder onto the host: what changed, catalog.json last; SFTP/FTPS/FTP and HTTPS PUT on UltraNet
    Affiliates.h/.cpp            the partners' credits (two tiers), the sales ledger and report, the links, QR codes as SVG, the go/ pages
  cli/Commands.h/.cpp            ultrastoreadmin <command>: Cli::Run(args)
  ui/AdminWindow.h/.cpp          the window's shell and its store pages (Overview, Publish, Keys, Settings); the jobs
  ui/AdminComponentPage.cpp      the form of one app or component: every setting, the texts, the pictures, the releases
  ui/AdminWaitingPage.cpp        what waits at the portal: the banner, the page, the sign-in, the notification
  ui/AdminTheme.h                the store window's theme, with Field (a labelled control)
  ui/main.cpp                    the window, or the commands; one copy per user
Tests/UltraStoreAdmin/           the core's tests (ctest: UltraStoreAdminCore)
Docs/UltraStoreAdmin/            this page, CHANGELOG.md, changelog.d/
```

The core opens no window, so the command line, the tests and a headless CI
leg use it as it is; the window is a client of the same core, so what it
does and what a command does never differ.

## The window

How the window looks is drawn in the store's
[`design/README.md`](../UltraStore/design/README.md): Overview, the apps
table with *Add an app or a component*, an app's form, Sales, Finance and
Publish.

`ultrastoreadmin` alone, or `ultrastoreadmin --store <dir>` alone, opens
the window on the store. It wears the store's look (the UltraStore shop
design: a white ground, ink text, the UltraStore blue, Manrope for the
headings, rounded surfaces and pill buttons - `AdminTheme.h`, the store's
`StoreTheme.h` a notch denser; its type and its sizes follow the theme as
the store's do - every other text in the theme's interface font, the
design's 14 px body the theme's `Body`, and every number of the design
through `Theme::Pt` (a font size) or `Theme::Px` (a length) at
`Theme::Unit()`, so a form keeps the design's proportions at any font size
or text scale. When the unit changes while the window is open, the window
is built again at the new one on the page that was open
(`AdminWindow::RebuildShell`): an open form goes through its draft, so its
unsaved edits stay; a text typed into another page's fields does not, and
while a job runs the rebuild waits for its end) (the default store is
`<data folder>/UltraStoreAdmin`, created on the first start). A sidebar
(`UltraCanvasSidebarNavigation`) lists the store's pages and then every
app and every runtime or library the database has, an item marked
*no release* until it has one; the page on the right is one of:

| Page | What it does |
|---|---|
| Overview | The dashboard of the design's `AdminDashboard` artboard: the last 30 days as tiles (what the buyers paid against the 30 days before, the paid orders and how many carried a code, the apps with how many lack a release or changed since the last publish, what the partners are owed), what was paid per week as a bar chart over twelve weeks, the top apps of the 30 days with their share, the latest sales, the last publish with the warnings the next one would raise, the apps lacking texts in the target languages, and the signing keys; *Check and publish* and the other buttons lead to the pages; *Add an app or a component* (id, name, kind) creates the record and opens its form. |
| Apps and components | The table of every record (the design's `AdminApps` artboard): name, id, kind, pricing with the trial, visibility, the latest release with its channel and date, how many of the target languages have texts, and the state - published, changed since the last publish, new and unpublished, deprecated with its successor, withdrawn, featured; the chips filter (all, apps, runtimes and libraries, changed, without a release, paid, featured), the field searches name and id, *Open* shows the form. |
| An app or component | The form: every setting of the table in the store's README - identity (id, kind, name, publisher, license, homepage, support, privacy, open source, source, the categories as chips of the store's fixed list, tags), the store settings (visibility, lifecycle and successor, age rating, account, monetary model with price, currency and trial days, free update period with its date), the texts per language (the source language, the language shown, *Add language*, *Translate the missing languages* through UltraAI, the machine ones marked), the pictures (the icon and the screenshots copied into `media/<id>/` by `ImportMedia`), the releases newest first with their packages, an inline editor for a new release and for a new package (the build's file into the package store, OS, processor, variants, minimum OS version, the entry suggested from the archive, public or restricted). Save writes the draft through `PutComponent`, which reads it back the way the store does; Revert reloads; Delete asks first. Leaving a form with unsaved edits asks. |
| Publish | The publish folder, the key, the passphrase, whether to copy the packages and media; *Check* builds the catalog and lists the warnings; *Publish* runs `Publish()` on a worker thread and reports the sequence, the counts and the warnings. Below it the upload: the server, the user, the password or the key file, *Upload* sends what changed (the status line names each file as it goes) and reports what went and what the server still has. |
| Keys | The keys with their public halves, *Export .pub…* and *Retire*; a new key from a name and a passphrase typed twice. |
| Affiliates and codes | The partners with their shares, who recruited them and what the ledger owes them; add or change one, switch one off, the join QR code. The codes with what they take off, the apps and the validity; a new code, its QR code, switch off, remove. A sale recorded by hand with what it credits. |
| Finance | The books from the ledger for a period - all time, a year, a month: the statement by currency (paid, given back by the refunds and chargebacks, the partners' credits, net to the store), net by month as a bar chart in the main currency, revenue by app, the partners with what they earned, what a reversal took back, what was paid out and what is owed, a payout recorded, the reversals; *Statement CSV* writes the period for the books. The design's VAT by country and statements archive are not here: the ledger knows no buyer country, and a statement is written when it is asked for. |
| Settings | The store's settings (the URLs, the languages, the UltraAI provider) and the publishers. |

The slow operations (a key's Argon2id seal, a publish, a translation) run
on a worker thread and report through `PostToUIThread`; the window refuses
to close while one runs. The status line at the bottom shows the outcome
of the last action, red when it failed.

### What waits at the portal

*Waiting for you* in the sidebar, with the number beside it. Until somebody
signs in, a quiet banner offers it (*Hide* puts it away). **Sign in** takes
the operator's account at the UltraStore portal - the email, the password,
the code where the account has a second factor - and the portal's address,
`https://store.ultraos.eu` unless changed; an address without `https://` is
refused, except on this machine.

From then on the program asks `GET /v1/operators/waiting` when it starts and
every five minutes:

- **The banner** stands above every page while something waits that the
  operator's role decides on: how many, of which kind, and how long the
  oldest waits. With nothing waiting it warns when advertising is switched
  on and no advertising policy is in force.
- **The page** lists the entries by kind, the longest waiting first, those
  of three days and more in the warning colour. **Open** shows the entry's
  page at the portal in the browser, the one beside a kind all of it; only
  the portal's own pages are opened. What another role decides is listed and
  says so; it does not warn.
- **A desktop notification** (UltraMessage) tells of what came since the
  program started, each entry once; one that was changed and sent again is
  told again. A click brings the page forward; on Windows it also starts the
  program when it has been closed since.

The portal's session lasts twelve hours. When it is over the banner says so
and offers the sign-in, also after a restart: a program that has stopped
hearing says that, rather than looking as if nothing waited. The same when
the portal cannot be reached and nothing was heard yet; after that the last
answer stays, with the time it was given. **Sign out** ends the session at
the portal. The program has to run to warn: closed, it does not ask.

## On disk

| What | Where |
|---|---|
| the admin store: `admin.sqlite`, `packages/`, `media/<id>/<file>` | `UltraCanvasDataFolderRoot() / "UltraStoreAdmin"` (`~/.local/share/UltraStoreAdmin`, `~/Library/Application Support/UltraStoreAdmin`, `%APPDATA%\UltraStoreAdmin`), or `--store <dir>` |
| the publish folder | wherever `publish <outdir>` says: `catalog.json`, `catalog.json.sig`, `media/`, `packages/`, `restricted/`, `go/`, `join/`, and the web store in its output (`web.output`). As HTML + JavaScript: `index.html`, `categories/` (with `free/` and `paid/`), `category/<id>/`, `publisher/<id>/`, `app/<id>/`, `<language>/...`, `search/`, `assets/`, `404.html`, `sitemap.xml`, `robots.txt`, `.htaccess`, `_headers`. As WebAssembly: the shadow pages and `ultrastore-web.wasm`, `ultracanvas-loader.js`, `runtime/<hash>/`, `ultrastore.png` |

The media paths in the catalog (`media/<id>/<file>`) are relative to the
catalog's URL, as the store expects, and to the admin store folder on this
side: `app media <id> icon <file>` copies the file there and records the
relative path, `publish` copies it into the publish folder under the same
path. The same import writes the picture at the web store's sizes beside
the original (`ImportMediaVariants`, `PackageStore.h`), each as AVIF
(quality 65) and WebP (lossless for an icon, quality 80 for a
screenshot), named `<stem>-<width>.avif` / `.webp`, with its width and
height:

- **an icon** at 64, 72, 112, 128, 144, 224 and 256 px - the HTML store's
  card, hero and app-page slots at 1x and 2x - never above 256 x 256;
- **a screenshot** at the widths the app page's strip (352 px high, at 1x
  and 2x) needs for its shape, and for the **detail view** a click opens
  at 1120, 1280 and 1920 px wide, fitted into **1920 x 1440 at most**
  (`MediaMaxSize`): a 3840 x 2400 picture gives 1920 x 1200 as its
  largest, a portrait 1080 x 2400 one 648 x 1440. Two widths within 6 %
  of each other are one file (`MediaVariantWidths`).

Never above the original. **Only the variants are published**: the
catalog's `icon` and `screenshots` name the largest WebP, and the PNG or
JPEG imported stays in the admin store - `publish` copies none of it. The
catalog names every file (`icon_variants`, `screenshot_variants`, the
store's README, *Catalog*). A picture imported before the sizes had heights
is written again from its original at the next `publish` (the report's
`media refreshed`). A format this machine's image library cannot write (no
AVIF encoder) is a warning, not a failure. The budgets - 12 KB for an icon
at 256 px, 120 KB for a screenshot at 1120 px, scaled with the area and
never under 2 KB - are warned about at import and listed by `publish`.

The settings in `admin.sqlite`:

| key | |
|---|---|
| `catalog.base_url` | where `catalog.json` will be served: `https://store.example/v1` |
| `packages.base_url` | where `packages/` and `restricted/` are served; the catalog's URL when unset |
| `store.contact` | how a future partner reaches the store's team to sign up (an address, a page); printed on the partners' join pages and the web store's |
| `web.output` | which web store `publish` lays beside the catalog. `html` is the store as HTML + JavaScript (`WebStoreHtml.h`). `wasm` is the WebAssembly store from `web.site_dir`. `off` writes none. Unset, a store with `web.site_dir` keeps the WebAssembly store and any other gets the HTML one |
| `web.navigation` | `swap` gives the HTML web store the swap navigation: in browsers that do not prerender pages, a click swaps the new page in place instead of loading it (UltraSite's *The swap navigation*). Unset or `load`: every click is a page load |
| `web.site_dir` | the web store build's `site/` folder (`Apps/UltraStore/web`, built under emcmake - or `site/` of a `wasm-build.yml` run's `ultrastore-web-dynamic` artifact): the WebAssembly store's module, loader and runtime, which `web.output` `wasm` lays beside the catalog with the HTML shadow pages |
| `web.store_download_url` | where the native store is downloaded; the web store's *Get UltraStore* |
| `texts.languages` | the languages `translate` fills, codes separated by spaces; set by `init` to the official list |
| `ai.provider`, `ai.base_url`, `ai.model` | the UltraAI translator's provider, server and model |
| `catalog.sequence`, `catalog.published_at` | the last publish; set by `publish`, never by hand |
| `upload.url`, `upload.user`, `upload.key_file` | where `upload` sends the publish folder (`sftp://user@host/path`, `ftps://`, `ftp://`, `https://`), the user when the URL names none, the SSH key file; the password is never kept |

## The command line

```
ultrastoreadmin [--store <dir>] <command>

init                                                     the database and the folders
settings [set <key> <value>]
key new <name> [--passphrase <p>] | list | export <id> <file.pub> | retire <id>
publisher add <id> <name> [<url>] | list | remove <id>
app import <component.json>                              an app or component, the catalog's object
app new <id> <name> [--kind app|runtime|library] [--publisher <id>]
app set <id> <field> <value>                             name publisher license homepage support_url privacy_url
                                                         source_url icon source_language categories tags screenshots
                                                         visibility lifecycle successor age_rating requires_account
                                                         open_source featured pricing.model price currency trial_days
                                                         updates.period updates.until
app text <id> summary|description <lang> <text or @file>
app media <id> icon|screenshot <file>                   copied into the media store, with its web sizes (AVIF and WebP)
app show <id> | list | export <id> <file> | remove <id>
release add <id> <version> [--channel beta] [--date <d>] [--depends <id>@<version> ...] [--notes <lang> <text>]
release remove <id> <version>
package add <id> <version> <file> --os <os> --arch <arch> [--variant <v> ...] [--min-os <v>] [--entry <path>] [--access public|restricted]
package entries <file> [--os <os>]                       the listing and the suggested entry
translate [<id>] [--languages <l> ...] [--redo]
build [-o <catalog.json>]                                the catalog, unsigned, for a look
publish <outdir> --key <id> [--passphrase <p>] [--no-copy]
web-site <catalog address|folder> <outdir> --url <address> [--download-url <url>] [--navigation swap] [--key <hex> ...] [--index] [--always]
upload <outdir> [--to <url>] [--user <name>] [--password <p>] [--key-file <pem>] [--all]
affiliate add <id> <name> [--contact <c>] [--share <percent>] [--recruit-share <percent>] [--recruited-by <id>]
affiliate list | show <id> | enable <id> | disable <id> | remove <id> | report | qr <id> <file.svg>
affiliate payout <id> <amount> <currency> [--note <text>] [--at <iso8601>]   what was paid to a partner; `report` says what is owed
code new <CODE> [--affiliate <id>] [--percent <n> | --amount <x> --currency <ccy>] [--apps <id> ...] [--from <d>] [--until <d>]
code list | enable <CODE> | disable <CODE> | remove <CODE> | link <CODE> | qr <CODE> <file.svg>
sale add <CODE|-> <app-id> <amount> <currency> [--at <iso8601>] | list
sale reversal <refund|chargeback> <reference|sale-no> <amount> <currency> [--at <iso8601>]   a reversal by hand, of the sale with that reference or that number in `sale list`; the partners' credits go back in proportion
sale reversals
finance report [<YYYY-MM>|<YYYY>]                        the statement by currency, the apps, the partners and what they are owed, the months
finance periods | statement [<period>] [-o <file.csv>]   the months with a sale; the report as CSV, for the books
```

Where the store buys is named in the settings: `payment.url` (the base,
published as the catalog's `payment_url`) and `payment.licence_key` (the
public half of the licence key, `GET /v1/keys`, published as
`licence_key`; publish warns while it is missing). `market.url` is
published as the catalog's `market_url`: where the store's app page sends
*Report a problem* (the UltraStore portal's root). The sales themselves
are not fetched: the portal keeps them, and a sale made elsewhere is
recorded with `sale add`.

A passphrase comes from `--passphrase`, else `ULTRASTOREADMIN_PASSPHRASE`,
else a line on standard input; the upload's password from `--password`,
else `ULTRASTOREADMIN_UPLOAD_PASSWORD`, else the same way when the target
has a user and no key file. `--all` sends every file, whatever the state
says. `package add` takes the access from the
app's pricing (`restricted` for a paid app) unless `--access` says.

A first catalog, end to end:

```
ultrastoreadmin init
ultrastoreadmin settings set catalog.base_url https://store.example/v1
ultrastoreadmin key new production                       # asks for the passphrase
ultrastoreadmin key export 1 Apps/UltraStore/keys/production.pub
ultrastoreadmin publisher add ultra-os-project "ULTRA OS Project" https://ultraos.eu
ultrastoreadmin app new org.ultraos.hello Hello --publisher ultra-os-project
ultrastoreadmin app text org.ultraos.hello summary en "Says hello"
ultrastoreadmin app text org.ultraos.hello description en @hello.md
ultrastoreadmin app media org.ultraos.hello icon hello.png
ultrastoreadmin release add org.ultraos.hello 1.0.0 --date 2026-10-27 --depends org.ultraos.runtime@0.9.410
ultrastoreadmin package add org.ultraos.hello 1.0.0 hello-1.0.0-linux-x86_64.zip --os linux --arch x86_64 --variant glibc-2.31
ultrastoreadmin translate
ultrastoreadmin publish /srv/store/v1 --key 1
ultrastoreadmin upload /srv/store/v1 --to sftp://deploy@store.example/srv/store/v1 --key-file ~/.ssh/id_ed25519
ultrastoreadmin affiliate add aff-super "Super Partner" --share 10 --recruit-share 5
ultrastoreadmin affiliate add aff-anna "Anna" --share 20 --recruited-by aff-super
ultrastoreadmin code new ANNA-20 --affiliate aff-anna --percent 20 --apps org.ultraos.hello
ultrastoreadmin code qr ANNA-20 anna.svg                 # the QR code of https://store.example/v1/go/ANNA-20
ultrastoreadmin sale add ANNA-20 org.ultraos.hello 23.92 EUR   # Anna earns 4.78, Super 1.20
ultrastoreadmin affiliate report
```

`publish` builds the catalog with the next sequence, copies the packages
and the media, signs the exact bytes, reads and verifies them back the way
the store does, and only then records the sequence. The store fetches
`https://store.example/v1/catalog.json`, trusts `production.pub`, and lists
Hello.

That is a store of one's own. The public UltraStore catalog is the
UltraStore portal's, and every publisher reaches it on the portal's pages -
the ULTRA OS Project's own apps too (the store's README, *The operator
tier*). The archive for `package add` comes from
`scripts/package-store-app.sh <App>`, cut out of the suite package (the
store's README, *Packaging an application for the store*).

## What publish checks

- The catalog parses with the store's `ParseCatalog`: every id is reverse
  DNS, every channel stable or beta, every package has an absolute URL.
- A package with no file in the package store and no URL of its own is
  left out with a warning; a release left without a package, and a
  component left without a release, likewise. An app without a summary, a
  publisher the database does not know, a missing picture: warnings.
- A restricted package on an app with a trial is warned about: *Try*
  installs the same package and fails without a licence, so an app with a
  trial keeps its package public.
- The signature verifies with the key's public half; a retired key does not
  sign; a wrong passphrase stops before anything is written.
- The codes in the catalog are the enabled ones whose partner, when they
  have one, is enabled too; a code naming an app the catalog does not list
  is warned about. A page per code is written as `go/<CODE>/index.html`,
  so the QR code's link `<catalog base>/go/<CODE>` is served by a plain
  static web server with no rewrite rule; a page per partner as
  `join/<affiliate>/index.html` behind the join QR code's link, naming who
  invites, what a partner earns, the id to name when signing up and the
  store's contact (`store.contact`). The uploader never deletes on the
  server, so a page once published stays reachable; `admin.sqlite`
  remembers every page ever published (`published_pages`, schema 4), and
  each publish writes one for every entry: the current page, or - for a
  code that left the catalog, a partner switched off, a code or a partner
  removed outright - a page that says the code is no longer valid or the
  invitation is closed, which the next upload puts in place of the stale
  one.
- The catalog is schema 2 and announces every active key (`trusted_keys`):
  to rotate, `key new`, publish once with the old key, then with the new
  one; `key retire` the old one afterwards.
- The pages under `go/` and `join/`, the retired ones included, have the
  look of the payment service's pages
  (`PageFrame.h`: the same stylesheet, the ULTRA OS mark at the top, a dark
  look where the browser asks for one); the mark comes from the
  framework's `media/icons/desktop/` and is copied to the publish folder's
  `media/` when publish finds it there.
- A picture variant over its budget (`MediaBudget`, `PackageStore.h`) is
  listed: a heavy picture is the usual reason a web store page is over its
  own budget.
- With `web.output` `html` - the default where `web.site_dir` is not set -
  the web store is laid beside the catalog as HTML + JavaScript
  (`WebStoreHtml.h`, written by UltraSite):
  - **Pages.** Discover, the categories (and `free/`, `paid/`), each
    category and each app that is not hidden. Each is complete and styled,
    with the store's design, a dark look, a search box and *Install* /
    *Try* / *Buy* as `ultrastore://app/<id>` links with the store's
    download beside them.
  - **Languages.** The same pages are written in every language of the
    apps' texts, under `<language>/`. Their words come from the store's
    own translations (`media/locale/<language>/UltraStore.json` and
    `Standard.json`), and the pages are joined by `hreflang` and a
    language switcher.
  - **Ratings.** An app the marketplace has reviews of carries their average
    and count (`rating` in the catalog): stars on its card and its page, a
    link to the reviews with `market.url` set, and `aggregateRating` in the
    page's structured data. They come with the marketplace's app object
    (`curl <market.url>/v1/apps/<id>`, then `app import`); there is no field
    and no command to type one, and an app without reviews claims none.
  - **Addresses.** They carry the catalog base's path (`/v1/`).
  - **The rest of the folder** is left alone. A missing picture or a
    page over its budget is a warning in the report, never a failed
    publish.
- With `web.output` `wasm` (the default where `web.site_dir` is set), the web store (`WebSite.h`,
  `Docs/UltraStore/WebstoreBrief.md`) is laid beside the catalog: a page
  for Discover, the categories, each category and each app that is not
  hidden (`index.html`, `categories/`, `category/<id>/`, `app/<id>/`, each
  an HTML shadow of what the module draws, with the texts, the icon as a
  `<picture>` of the catalog's variants, the `ultrastore://` link, a
  canonical link and the preview tags), the module `ultrastore-web.wasm`,
  the runtime's loader (it looks for the UltraCanvas extension first and
  falls back to the site's runtime), and the runtime under
  `runtime/<first 12 hex digits of its .wasm's SHA-256>/`, so the host can
  serve it with a one-year cache and a new runtime is a new folder. A site
  folder without the module gives the pages without the script, warned
  about; nothing is deleted on a later publish, as with the other pages.
- The sequence is recorded only after the files are in place, so a failed
  publish leaves the next one at the same number.

## A site of its own

`publish` lays the HTML store beside the catalog it wrote. `web-site`
builds the same store from a catalog somebody else published, as a site of
its own. That is how the UltraStore portal gets a second store beside its
Django pages, the same apps in the other technology, to compare the two:

```
ultrastoreadmin web-site https://store.ultraos.eu/v1 ultrasite --url https://store.ultraos.eu/ultrasite --market reviews,ads,affiliates
```

It needs no admin database. The catalog is fetched and checked as the
store does it: signed by a key this program was built with
(`Apps/UltraStore/keys/`) or one given with `--key`, and never older than
the one seen before.

| | |
|---|---|
| the catalog | the address of the folder `catalog.json` and `catalog.json.sig` are in, or such a folder on this machine |
| `<outdir>` | the site's own folder. A build deletes what an earlier one left there, so it takes a new folder, an empty one, or one it wrote before (`.ultrastore-site` says so), and refuses any other |
| `--url` | where the site will be served; a path (`/ultrasite`) goes into every address |
| `--download-url` | where a visitor gets the UltraStore app |
| `--market` | what the marketplace has beside its shops, which the catalog does not say, comma-separated: `reviews` (it takes reviews: an app nobody rated invites to), `ads` (the invitations to advertise, the library of advertisements), `affiliates`. The pages link to what is named, so name nothing the server answers with *not found* |
| `--dark` | the dark look too, and the switch to it. Without it the site is light, as the portal is |
| `--index` | let search engines list it. Without it every page is `noindex`, because it stands beside the store they know already |
| `--always` | build although the folder shows this catalog already |

It looks as the portal does: the same widths, header, featured app, cards,
lists and app page, taken from `static/portal/portal.css` and measured
against the live pages at five widths. A change to the portal's stylesheet
is a change to make here (`kStoreCss` in `core/WebStoreHtml.cpp`). What
differs on purpose: under 992 px the menu is a panel over the page (the
browser's own popover, no script), the shops in it are listed open, and an
advertisement's place shows the invitation only - which advertisement is
shown is decided per visit, on the portal's server.

The pages are those the catalog can fill: the start page with a row per
category, all apps, the categories, the publishers, the apps with their
direct downloads, the search. What needs an account or a server leads to
the catalog's `market_url`: *Sign in*, the reviews, *Report a problem*. A
purchase and an installation are the UltraStore app's, as everywhere. The
shops, the news, the advertisements and the basket are the portal's alone.

**On the server** (`Server/UltraStorePortal/deploy/ultrasite-nginx.conf`)
it is a folder nginx serves, with nothing running behind it. Once:

```
mkdir -p /var/lib/ultrasite/site && chown <the account that uploads> /var/lib/ultrasite/site
cp deploy/ultrasite-nginx.conf /etc/nginx/snippets/
# in the server block of store.ultraos.eu, above `location / {`:
#   include /etc/nginx/snippets/ultrasite-nginx.conf;
nginx -t && systemctl reload nginx
```

and whenever the catalog has changed, where UltraStoreAdmin is (`init`
once before the first `upload`, which remembers what the server has):

```
ultrastoreadmin web-site https://store.ultraos.eu/v1 ultrasite --url https://store.ultraos.eu/ultrasite --market reviews,ads,affiliates
ultrastoreadmin upload ultrasite --to sftp://<user>@store.ultraos.eu/var/lib/ultrasite/site --key-file <the key>
```

Both do nothing when nothing is new, so a cron line or a scheduled task may
run them as often as it likes. An app that was withdrawn is gone from the
folder here, but `upload` never deletes on the server: it names what is
left over there.

**Comparing them.** `scripts/compare_web_stores.mjs` opens the same pages
of both in Chromium, taking turns, on a phone with a slow connection and on
a desktop, and prints what each sent and when its content was there, for a
first and a second visit, then what each does without script, in a dark
system and in its headers:

```
node scripts/compare_web_stores.mjs https://store.ultraos.eu https://store.ultraos.eu/ultrasite
```

It is a visitor's view, one page at a time. With `--map` and `--cert` it
measures a copy of both on one machine before anything is on the server
(the script's header).

## Milestones

1. **0.1.0** core and command line (this page).
2. **The window** (*The window* above): the apps on the left, the form with
   every setting on the right, the releases and packages, publish with the
   warnings, the keys - on `UltraStoreAdminCore`, so the window and the
   commands never disagree.
3. **Upload** to the host: `upload` and the Publish page's *Upload*,
   SFTP / FTPS / FTP / HTTPS PUT through UltraNet (*Decisions*, *How do the
   files reach the server?*).
4. **Affiliates and codes** (*Decisions*): the partners, two tiers, the
   codes in the catalog, QR codes and links, the ledger and the report.
   Built; superseded as the design by UltraAffiliates (the note above *The
   pieces*).
5. **Payment**: Stripe, or Paysafe with Skrill Quick Checkout (the store's README,
   *Payment*), the signed URLs for `restricted/`, the catalog naming the
   service from the `payment.*` settings. `sale sync`, which pulled the
   sales into the ledger, went with the payment service (2026-12-04).
6. **The marketplace** (the store's README, *The operator tier*): built
   in November 2026 as the `market` commands and the window's
   *Marketplace* page on the marketplace service, and removed with that
   service on 2026-12-04, unused. A publisher applies, submits and reads
   the operator's decisions on the UltraStore portal's pages; `publish`
   here stays for a store of one's own.
