# UltraStoreAdmin

The store's admin backend: the program the people who publish run. It keeps
the apps, runtimes and libraries with every setting the catalog carries,
the publishers, the files behind the packages and the signing key; it
translates the texts into every official language; and it generates the
catalog, signs it and lays it out for the web server - verified with the
store's own verifier before anything is called published. One program,
`ultrastoreadmin`: the window when started plainly, the commands when given
one.

> **2026-12-04: the two services this program speaks to are removed from
> the repository** - the payment service (`Server/UltraStorePay`: `sale
> sync`) and the marketplace service (`Server/UltraStoreMarket`: `market
> apply`, `submit`, the notices). The UltraStore portal
> ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md))
> sells and keeps its own sales, and a publisher works in its developer
> console. Those commands have no service to speak to; what this page says
> of them is the record of what they do against one.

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
| Which languages? | The EU's 24 official languages, the EFTA countries' and the UK's, then the other markets the apps ship to (Ukrainian, Turkish, Serbian, Russian, Arabic, Hebrew, Hindi, Indonesian, Japanese, Korean, Thai, Vietnamese, Chinese simplified and traditional, Brazilian Portuguese): `Translation.cpp`, narrowed or widened by the setting. |

> **Affiliates: where this stands (2026-11-26).** The partners, the two
> tiers and the ledger described here are what this tool does, and they are
> the earlier scheme. The owner has decided **UltraAffiliates**
> ([`Docs/Research/UltraAffiliatesDesignProposal.md`](../Research/UltraAffiliatesDesignProposal.md))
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
    WebSite.h/.cpp               the web store's site in the publish folder: the HTML shadow pages, the module, the runtime under its hash
    Translation.h/.cpp           the official languages; TranslateComponent over an ITextTranslator; the UltraAI one
    Uploader.h/.cpp              the publish folder onto the host: what changed, catalog.json last; SFTP/FTPS/FTP and HTTPS PUT on UltraNet
    Affiliates.h/.cpp            the partners' credits (two tiers), the sales ledger and report, the links, QR codes as SVG, the go/ pages
  cli/Commands.h/.cpp            ultrastoreadmin <command>: Cli::Run(args)
  ui/AdminWindow.h/.cpp          the window's shell and its store pages (Overview, Publish, Keys, Settings); the jobs
  ui/AdminComponentPage.cpp      the form of one app or component: every setting, the texts, the pictures, the releases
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
design: a white ground, ink text, the UltraStore blue, Manrope over Inter,
rounded surfaces and pill buttons - `AdminTheme.h`, the store's
`StoreTheme.h` a notch denser) (the default store is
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
| Finance | The books from the ledger for a period - all time, a year, a month: the statement by currency (paid, given back by the refunds and chargebacks, the partners' credits, net to the store), net by month as a bar chart in the main currency, revenue by app, the partners with what they earned, what a reversal took back, what was paid out and what is owed, a payout recorded, the reversals; *Statement CSV* writes the period for the books; *Sync sales* pulls the sales and the reversals. The design's VAT by country and statements archive are not here: the ledger knows no buyer country, and a statement is written when it is asked for. |
| Settings | The store's settings (the URLs, the languages, the UltraAI provider) and the publishers. |
| Marketplace | The design's `AdminMarketplace` artboard: without a merchant id, *Apply for a shop* (the name, the contact, the email, the website, a line about the publisher; signed with the key behind the passphrase) and *Check the application*, which sets `market.merchant_id` once approved; with one, the standing, *Your shop's profile* (name, contact, website, description, saved with `PUT /v1/merchants/me`), the notices with *Acknowledge*, the terms with *Accept the terms*, *Submit a release*, the submissions and the reports. |

The slow operations (a key's Argon2id seal, a publish, a translation) run
on a worker thread and report through `PostToUIThread`; the window refuses
to close while one runs. The status line at the bottom shows the outcome
of the last action, red when it failed.

## On disk

| What | Where |
|---|---|
| the admin store: `admin.sqlite`, `packages/`, `media/<id>/<file>` | `UltraCanvasDataFolderRoot() / "UltraStoreAdmin"` (`~/.local/share/UltraStoreAdmin`, `~/Library/Application Support/UltraStoreAdmin`, `%APPDATA%\UltraStoreAdmin`), or `--store <dir>` |
| the publish folder | wherever `publish <outdir>` says: `catalog.json`, `catalog.json.sig`, `media/`, `packages/`, `restricted/`, `go/`, `join/`, and the web store in its output (`web.output`). As HTML + JavaScript: `index.html`, `categories/` (with `free/` and `paid/`), `category/<id>/`, `app/<id>/`, `<language>/...`, `search/`, `assets/`, `404.html`, `sitemap.xml`, `robots.txt`, `.htaccess`, `_headers`. As WebAssembly: the shadow pages and `ultrastore-web.wasm`, `ultracanvas-loader.js`, `runtime/<hash>/`, `ultrastore.png` |

The media paths in the catalog (`media/<id>/<file>`) are relative to the
catalog's URL, as the store expects, and to the admin store folder on this
side: `app media <id> icon <file>` copies the file there and records the
relative path, `publish` copies it into the publish folder under the same
path. The same import writes the picture at the web store's sizes beside
the original (`ImportMediaVariants`, `PackageStore.h`): an icon at 64, 128
and 256 px, a screenshot at 560 and 1120 px wide, never above the
original, each as AVIF (quality 65) and WebP (lossless for an icon,
quality 80 for a screenshot), named `<stem>-<width>.avif` / `.webp`; the
catalog names them (`icon_variants`, `screenshot_variants`, the store's
README, *Catalog*). A format this machine's image library cannot write
(no AVIF encoder) is a warning, not a failure. The budgets - 12 KB for an
icon at 256 px, 120 KB for a screenshot at 1120 px, less for a smaller
size but never under 2 KB - are warned about at import and listed by
`publish`.

The settings in `admin.sqlite`:

| key | |
|---|---|
| `catalog.base_url` | where `catalog.json` will be served: `https://store.example/v1` |
| `packages.base_url` | where `packages/` and `restricted/` are served; the catalog's URL when unset |
| `account.url` | the account service the store signs in to (the earlier `Server/UltraStoreAccount`, removed from the repository 2026-12-02), written into the catalog as `account_url`; unset, the store has no *Sign in* |
| `store.contact` | how a future partner reaches the store's team to sign up (an address, a page); printed on the partners' join pages and the web store's |
| `web.output` | which web store `publish` lays beside the catalog. `html` is the store as HTML + JavaScript (`WebStoreHtml.h`). `wasm` is the WebAssembly store from `web.site_dir`. `off` writes none. Unset, a store with `web.site_dir` keeps the WebAssembly store and any other gets the HTML one |
| `web.navigation` | `swap` gives the HTML web store the swap navigation: in browsers that do not prerender pages, a click swaps the new page in place instead of loading it (UltraSite's *The swap navigation*). Unset or `load`: every click is a page load |
| `web.site_dir` | the web store build's `site/` folder (`Apps/UltraStore/web`, built under emcmake - or `site/` of a `wasm-build.yml` run's `ultrastore-web-dynamic` artifact): the WebAssembly store's module, loader and runtime, which `web.output` `wasm` lays beside the catalog with the HTML shadow pages |
| `web.store_download_url` | where the native store is downloaded; the web store's *Get UltraStore* |
| `texts.languages` | the languages `translate` fills, codes separated by spaces; set by `init` to the official list |
| `ai.provider`, `ai.base_url`, `ai.model` | the UltraAI translator's provider, server and model |
| `catalog.sequence`, `catalog.published_at` | the last publish; set by `publish`, never by hand |
| `payment.sales_seq`, `payment.reversals_seq` | how far `sale sync` has read the payment service's sales and its reversals; set by the sync, never by hand |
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
upload <outdir> [--to <url>] [--user <name>] [--password <p>] [--key-file <pem>] [--all]
affiliate add <id> <name> [--contact <c>] [--share <percent>] [--recruit-share <percent>] [--recruited-by <id>]
affiliate list | show <id> | enable <id> | disable <id> | remove <id> | report | qr <id> <file.svg>
affiliate payout <id> <amount> <currency> [--note <text>] [--at <iso8601>]   what was paid to a partner; `report` says what is owed
code new <CODE> [--affiliate <id>] [--percent <n> | --amount <x> --currency <ccy>] [--apps <id> ...] [--from <d>] [--until <d>]
code list | enable <CODE> | disable <CODE> | remove <CODE> | link <CODE> | qr <CODE> <file.svg>
sale add <CODE|-> <app-id> <amount> <currency> [--at <iso8601>] | list
sale sync [--from <url>] [--token <t>]                   the paid orders and the subscriptions' renewals from the payment service, once each, and its refunds and chargebacks
sale reversal <refund|chargeback> <reference|sale-no> <amount> <currency> [--at <iso8601>]   a reversal by hand, of the sale with that reference or that number in `sale list`; the partners' credits go back in proportion
sale reversals
finance report [<YYYY-MM>|<YYYY>]                        the statement by currency, the apps, the partners and what they are owed, the months
finance periods | statement [<period>] [-o <file.csv>]   the months with a sale; the report as CSV, for the books
market standing                                          where this merchant stands at the marketplace: active, paused (terms), suspended; strikes
market submit <app-id> [--key <id>] [--passphrase <p>] [--answers <submission>]
                                                         the app as saved here, signed, to the operator's review; its packages from
                                                         this store's packages folder into the operator's package store, when it keeps one
market upload <submission> <app-id>                      the app's packages into the operator's package store again (after a failed upload)
market submissions | withdraw <submission>               every submission with its last decision; one taken back
market notices [--all] | ack <notice>                    the operator's notices (the unacknowledged, or all); one acknowledged
market terms [accept <version> --by <name>]              the terms in force; an acceptance
market reports                                           the reports about this merchant, the reporter removed by the service
```

The payment service is named in the settings: `payment.url` (its base,
published as the catalog's `payment_url`), `payment.licence_key` (the
public half of its licence key, `GET /v1/keys`, published as
`licence_key`; publish warns while it is missing), `payment.token` (the
bearer token for `sale sync`, or `ULTRASTORE_PAY_ADMIN_TOKEN`), and
`payment.sales_seq` and `payment.reversals_seq`, which `sale sync` keeps for itself. The window's
*Affiliates and codes* page has *Sync sales*.

**The marketplace** (`Market.h`; the marketplace service, `Server/UltraStoreMarket`,
removed 2026-12-04) is named by `market.url` (the service's base) and
`market.merchant_id` (the id the operator registered this backend under,
with the public half of its key); `market.key` names the key that signs,
the first active one when empty. A backend without a merchant id applies
for one: `market apply <name> --contact <c>` sends the shop's name, the
contact, an email for the operator, the website and a description with
the key's public half, signed by that key, and keeps the application's id
and secret (`market.application_id`, `market.application_secret`);
`market application` asks what became of it and, once the operator
approved, sets `market.merchant_id`. `market profile` shows the profile
the service holds and changes it (`--name`, `--contact`, `--website`,
`--description`; the website is the publisher's page in the catalog), and
`--rotate-key <id>` sends another of this backend's keys as the new one,
signed with the old, then names it in `market.key`. Every `market` request is signed with
that key - `Authorization: Merchant <id>:<timestamp>:<signature>` over
the method, the path, the timestamp and the body, as the service's
`auth.py` verifies it - so the passphrase is asked for as it is for
`publish`. A submission carries the app's component object as
`PutComponent` reads it back, a signature over its canonical JSON (keys
sorted, no spaces, UTF-8 as it is: `CanonicalJson`, the same bytes the
service's `canonical()` writes), and the packages by file (the path
under the packages server), SHA-256 and size. The window's *Marketplace*
page does the same with a passphrase field - the standing, the notices
with *Acknowledge*, the terms with *Accept the terms*, *Submit a release*,
the submissions, the reports - and the operator's unacknowledged notices
show as a banner above every page until acknowledged.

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
marketplace's, and every merchant reaches it with `market submit` - the
ULTRA OS Project's own apps too (decided 2026-11-18, the store's README,
*The operator tier*). The archive for `package add` comes from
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
5. **Payment**: Paysafe with Skrill Quick Checkout (the store's README,
   *Payment*), the signed URLs for `restricted/`, `sale sync` pulling the
   sales into the ledger, the catalog naming the service from the
   `payment.*` settings.
6. **The marketplace** (the store's README, *The operator tier*): the
   `market` commands and the window's *Marketplace* page (*The command
   line*): `market submit` sends a release to the operator's service
   signed with this backend's key, the notices show as a banner until
   acknowledged, the terms are read and accepted there, the standing and
   the reports about this merchant are shown; `publish` stays for a
   private or test catalog. Self-service (2026-11-19): `market apply`
   asks the operator for a shop with this backend's key, `market
   application` sets the merchant id once approved, `market profile`
   edits the profile the catalog shows and rotates the key; the window's
   page has the three states. The packages (2026-11-20): `market submit`
   and the page's *Submit* send each package of the app from this store's
   `packages/` folder into the operator's package store right after the
   submission, when the operator keeps one (the `packages` check says
   *waiting*); `market upload` sends them again. The operator's publish
   then lays them out beside the public catalog, so no server of one's
   own is needed for the marketplace. Next: the review pipeline.
