# Paid plans: the implementation guide

**Date:** 2026-12-24
**Status:** Written before the code. What is marked *exists* was read in the
tree on this date; everything else is **to be built** and may change when it
is. Correct this page in the same pull request that builds a part of it.
**Why it is cut this way**, the prices, the law and the open decisions:
[`Docs/Research/PaidPlansConcept.md`](../Research/PaidPlansConcept.md).

For whoever builds the plans in the portal, a service behind one, or an
application that uses one. In a hurry: §1 (the rules), §3 (the names), and
the checklist in §12.

| § | |
|---|---|
| 1 | The rules |
| 2 | The parts, and which of them exist |
| 3 | Entitlements: the names and values |
| 4 | The portal |
| 5 | The calls |
| 6 | Tickets: how a service knows what a person may do |
| 7 | What an application links and shows |
| 8 | UltraCloud Storage and UltraFiler |
| 9 | ChatCube with UltraCloud |
| 10 | ChatCube Enterprise |
| 11 | UltraAI Cloud |
| 12 | Checklist: an application, a service, a plan |
| 13 | Tests |
| 14 | Order of work |

---

## 1. The rules

1. **The server decides, the application shows.** An application that checks
   a plan and a server that does not is a plan anybody can have for nothing.
   Every limit is refused by the service that carries it.
2. **Ask for an entitlement, never for a plan.** No plan's name or code, and
   no price, in an application's source. `if (plan == "enterprise")` is a bug.
3. **Without an account everything free works.** No start-up waits for the
   account, no error is shown because nobody is signed in, and nothing is
   asked of the network until a feature needs it.
4. **The account's access token goes to the account and the store and to
   nobody else.** It opens the person's recovery keys (scope
   `recovery_keys`), and ChatCube lets a person name a relay of their own.
   Every other service gets a ticket (§6).
5. **An offer is shown where it is needed:** when the person does the thing
   that needs a plan, and in the settings. Never at the start, never as a
   notification, never twice for one action.
6. **Being offline takes nothing away.** The last answer counts until the
   paid period it names has ended.
7. **An end is said once and destroys nothing.** Read, download and delete
   go on working.
8. **On iOS no offer at all** - no price, no button, no "get it on our
   website". The plan is shown when there is one (§7.4).
9. Every text through `Tr`, as everywhere.

## 2. The parts, and which of them exist

| Part | Where | State |
|---|---|---|
| Sign-in, shared session, renewal of tokens | `UltraAccountCore`: `CurrentSession()`, `Client` | exists |
| Orders, renewals, refunds, invoices, VAT | portal `billing/` | exists |
| Storage plans | portal `storage/`, `/storage/`, `/v1/storage` | exists; becomes the first product of `plans/` (§4) |
| Plans, entitlements, tickets, organisations | portal `plans/`, `organisations/` | to build |
| Entitlements and tickets for an application | `UltraAccountCore` | to build (§7.1) |
| The plan dialog and the settings line | `UltraAccountUI`, a new library beside it | to build (§7.2) |
| A drive for the account | `UltraCloud` provider `ultracloud` and `UltraAccountCloud` | to build (§8) |
| The storage | a Nextcloud of our own | to set up (§8) |
| The AI gateway | `Server/UltraAIGateway` | to build (§11) |
| Meetings | relay calls, a LiveKit server | to build (§10) |

```
 application ── UltraAccountCore ──► account.ultraos.eu   entitlements, tickets,
     │                                    (portal)         storage password
     │                                       │
     │ opens the browser                     │ sets the quota (provisioner)
     ├──────────────► store.ultraos.eu/plans │
     │                    pays (Stripe)      ▼
     ├── password ──────────────────────► UltraCloud storage
     ├── ticket ────────────────────────► UltraAI gateway
     └── ticket ────────────────────────► ChatCube relay ── token ──► LiveKit
```

## 3. Entitlements: the names and values

An entitlement is a key with a value. This table is the registry: a new key
is added here first, with its service and its default.

| Key | Type | Without a plan | Enforced by |
|---|---|---|---|
| `storage.bytes` | number | the operator's free amount (5 GB = 5368709120) | the storage |
| `chatcube.cloud` | yes/no | no | the storage, by its quota |
| `chatcube.file_bytes` | number | 67108864 (64 MiB) | see below |
| `chatcube.meetings` | yes/no | no | the relay |
| `chatcube.meeting_people` | number | 0 | the relay, through LiveKit's room limit |
| `chatcube.meeting_minutes` | number | 0 | the relay |
| `ai.cloud` | yes/no | no | the gateway |
| `ai.allowance` | number, a thousandth of a euro a month at our cost | 0 | the gateway |
| `ai.period` | date: the day this month's allowance began; the portal works it out from the first payment, no plan grants it | none | the gateway |
| `ai.capabilities` | list | empty | the gateway |
| `ai.models` | list of model groups | empty | the gateway |

- **Names:** `<service>.<what>`, small letters. The part before the dot
  decides which service's ticket carries it (§6).
- **Several plans at once are merged:** the largest number, *yes* before
  *no*, lists joined. So an Enterprise seat with 100 GB beside a person's own
  1 TB gives 1 TB, not 1.1.
- **A key an application does not know is ignored; a key it asks for and
  does not get has the default of this table.** Old applications and new
  plans get along without either knowing.
- **Bytes** are counted in 1024 (1 GB = 1024³), as the portal does.
- `chatcube.file_bytes` is the one key only the application holds itself to.
  That is accepted: what a changed application gains is a larger file in
  storage its owner pays for.

**What the plans of the concept grant.** Rows in the database, not code:

| Plan (`product/code`) | Grants |
|---|---|
| `storage/100gb` | `storage.bytes` = 100 GB, `chatcube.cloud`, `chatcube.file_bytes` = 2 GiB |
| `storage/500gb`, `storage/1tb` | the same with 500 GB, 1 TB |
| `ai/cloud` | `ai.cloud`, `ai.allowance` = 4500, `ai.capabilities` = chat, translate, transcribe, vision, embeddings, `ai.models` = standard |
| `ai/pro` | the same with 11000, and `ai.models` = standard, large |
| `chatcube/enterprise`, per seat | `chatcube.meetings`, `.meeting_people` = 100, `.meeting_minutes` = 1440, `chatcube.cloud`, `chatcube.file_bytes` = 2 GiB, `storage.bytes` = 100 GB |

**Decided (2026-12-24): a person's paid ChatCube is the storage plan.** There
is no `chatcube` plan for one person, and ChatCube offers `product:
"storage"` for everything but meetings. So **every** paid storage plan has to
grant `chatcube.cloud` and `chatcube.file_bytes`: `/operator/plans/` fills
both in for a new storage plan, and warns when one is saved without them.

## 4. The portal

### 4.1 From `storage/` to `plans/`

`storage/` has the right shape - offers as rows, one hidden listing the
orders name, a snapshot of what was bought - for one product. It becomes
`plans/`:

```python
class Plan(models.Model):
    product  = models.SlugField()            # storage, ai, chatcube
    code     = models.SlugField()            # 100gb, pro - fixed once sold; unique with product
    name     = models.CharField(max_length=60)
    monthly  = models.DecimalField(null=True, ...)
    yearly   = models.DecimalField(null=True, ...)
    per_seat = models.BooleanField(default=False)   # sold to an organisation, prices without VAT
    active   = models.BooleanField(default=True)
    rank     = models.PositiveSmallIntegerField()   # the order they are shown in
    grants   = models.JSONField()                   # {"storage.bytes": 107374182400, ...}

class PlanPurchase(models.Model):
    order   = models.OneToOneField(Order, related_name="plan", ...)
    plan    = models.ForeignKey(Plan, on_delete=models.PROTECT)
    grants  = models.JSONField()             # as they were when it was bought
    seats   = models.PositiveIntegerField(default=1)
    organisation = models.ForeignKey("organisations.Organisation", null=True, ...)
```

- **`grants` is copied to the purchase.** A running subscription keeps what
  it was sold with; to give more to those who have it, the operator changes
  their purchases on purpose.
- **`grants` is checked when saved** against the registry of §3, held in
  `plans/registry.py`: an unknown key or a wrong type is refused.
- **One subscription per product.** Another plan of the same product
  replaces it as another size does today (`storage.services.order_paid`):
  the earlier one is not renewed. The rule must compare the *product*, or a
  storage order would end an AI subscription.
- **`/storage/`, `/v1/storage` and `/v1/storage/plans` stay** as views of the
  product `storage`. They are documented; no application calls them yet.
- **The migration** turns each `StoragePlan` and `StoragePurchase` into its
  new row. No plan has been sold, so do it before the first one is.

**Where storage orders are special today.** `Order.is_storage` becomes
`Order.is_service` (kind `service`, the constant `SERVICE`) in all of these:

| File (under `ultrastore_portal/`) | What for |
|---|---|
| `store/constants.py`, `store/models.py:237` | the kind itself |
| `billing/models.py:112` | the property |
| `billing/services.py:491` | `order_paid` |
| `billing/split.py:60` | the store keeps the whole net |
| `affiliates/services.py:633` | nobody earns on it |
| `web/pay.py:124, 183, 224`, `templates/pay/order.html:16` | the texts of the order's page |
| `web/operator.py:111` | not in the list of apps |
| `accounts/closure.py:63, 182` | an account with a renewed plan is not closed, an erased one ends it |

### 4.2 What an account may do

`plans/services.py`:

```python
def entitlements(user) -> dict       # the defaults, merged with every purchase that lasts and every seat
def plans_of(user) -> list[...]      # for the pages and /v1/me/entitlements
def changed(user) -> None            # after the commit: the provisioners, the caches
```

A purchase *lasts* as `StoragePurchase.lasts` says it: paid, not revoked,
`valid_until` (the paid period and seven days of grace) not over.

**`changed()` has to be called from every place that alters one of these:**
`_settle`, `_renew`, `_subscription`, `_chargeback`, `_refunded` in
`billing/services.py`; a seat given or taken; a plan's or purchase's grants
edited; an account closed, opened again or erased.

**And nothing at all happens when a period simply ends:** `valid_until`
passes, and no code runs. So a timer, `ultrastore-portal plans maintain`,
every ten minutes, calls `changed()` for each purchase whose end passed
since the last run, repeats provisioning that failed, and sends the mails of
§4.6.

### 4.3 Provisioners

A service that has to be *told* - the storage has a quota to set - gets a
provisioner. One that checks a ticket at each request - the gateway, the
relay - needs none.

```python
class Provisioner:
    prefix = ""                                    # "storage"
    def apply(self, user, entitlements: dict) -> None: ...     # may be called twice with the same
    def erase(self, user) -> None: ...                         # the account is gone
```

`changed()` writes a `ProvisionJob` (user, provisioner, wanted values, tries,
last error) in the same transaction and runs it after the commit; what fails
is repeated by the timer, more slowly each time, and is listed on the
operator's page after the fifth. **A payment must never fail because the
storage did not answer.** `apply` always writes the values of *now*, not the
job's, so that two jobs out of order do no harm.

### 4.4 Seats, organisations, proration

- `Organisation` (name, address, country, `vat_id`, `vat_checked_at`),
  `OrganisationMember` (user, role owner / admin / member, `seat` yes/no),
  `OrganisationInvitation` (e-mail, hash of a code, ends after 14 days).
  Not the store's `Publisher`: that one sells, this one buys.
- **The seats given are never more than the seats paid.** Checked in the
  transaction that gives one, with the purchase locked.
- **The trap in `billing`:** `open_order(quantity=5)` sets
  `amount = unit * 5` but `list_price = unit`, and `list_price` is what a
  renewal costs (`order_purchase`: `renewal=order.list_price`) and what
  `_renew` accepts. Tried with five seats at 7.90: **Stripe refuses the
  purchase** (*A subscription whose first payment differs from the later
  ones is not built*), **and Skrill would take 39.50 once and 7.90 every
  month after.** Give the order a renewal amount of its own before seats are
  sold, with a test for it.
- **Another number of seats** in the middle of a period needs a new method
  in the provider interface (`billing/providers/base.py`), which has
  `hand_off`, `refund` and `end_recurring` only:

  ```python
  def change_recurring(self, recurring: str, *, amount: Decimal, currency: str, charge_now: Decimal, once: str) -> str
  ```

  More seats: the difference for the rest of the period is charged now.
  Fewer: from the next period. Skrill cannot do it; seats are then offered
  with Stripe only.
- **VAT id and reverse charge** (*What comes next*, 2, in the portal's
  README) come before the first Enterprise plan is sold.

### 4.5 Pages

| Page | |
|---|---|
| `/plans/` | every product; `?product=storage` for one, `&account=<subject>` from an application |
| `/plans/<product>/<code>/monthly`, `/yearly` | buy |
| the account's page | the plans with their state, the next payment, *Cancel*; AI's bar; a link to each invoice |
| `/organisation/` | seats, invitations, invoices |
| `/operator/plans/` | plans and grants, who has how many, failed provisioning |

**The account in the browser may be another one than the application's.**
Whoever has two could pay for the wrong one. The application adds
`account=<its subject>`; where the browser's differs, the page says whose
plan it would be and offers to switch (`prompt=select_account`, which
exists) before anything can be bought.

### 4.6 Mails

Receipt and invoice exist. New: *the payment failed* (with the day the plan
ends), *the plan has ended* (with what that means for this product), and for
storage over its limit the three notices before anything is deleted (§8.5).

## 5. The calls

Errors are `{"error", "error_description"}` as everywhere in the portal.
Nothing here is cached by a proxy (`Cache-Control: no-store`) but
`/v1/plans`.

**`GET <store>/v1/plans`** - public. What can be bought; empty until there is
an offer and while the store cannot sell.

```json
{"currency": "EUR", "url": "https://store.ultraos.eu/plans/",
 "plans": [{"product": "storage", "plan": "100gb", "name": "100 GB",
            "monthly": "1.99", "yearly": "19.99", "per_seat": false,
            "vat_included": true, "grants": {"storage.bytes": 107374182400}}]}
```

**`GET <account>/v1/me/entitlements`** - `Authorization: Bearer <access token>`.

```json
{"entitlements": {"storage.bytes": 107374182400, "chatcube.cloud": true,
                  "chatcube.file_bytes": 2147483648},
 "plans": [{"product": "storage", "plan": "100gb", "name": "100 GB",
            "cycle": "year", "state": "active",
            "ends": "2027-12-31", "renews": "2027-12-24",
            "organisation": ""}],
 "setting_up": ["storage"],
 "plans_url": "https://store.ultraos.eu/plans/",
 "refresh_after": 3600}
```

- `state`: `active`, `failing` (a payment failed; still usable), `cancelled`
  (usable until `ends`). `ends` is the last usable day, the grace included.
- `setting_up`: bought, and the service has not been told yet.
- **Only for our own applications.** `provider.person_of(token)` accepts a
  live token of *any* client, also of a stranger's service one day. This call
  needs a new `person_of_ours(token)`, which also asks for `client.trusted`.
  A new scope would be the textbook way, but every person signed in today
  would have to sign in again to get it.

**`POST <account>/v1/me/service-ticket`** `{"service": "ai"}` ->
`{"ticket": "eyJ...", "expires_in": 3600}`. `404 unknown_service`. A person
without a plan gets a ticket too, with the defaults in it: the service says
no, in its own words. Limited to 60 an hour for a person.

**`POST <account>/v1/me/storage-credentials`** `{"device": "UltraFiler -
dana-laptop"}` -> `{"server", "user", "password"}` (§8.2).
`DELETE .../storage-credentials/<id>` takes one back.

**On the gateway:** `GET /v1/usage` (§11). **On the relay:** §10.

## 6. Tickets: how a service knows what a person may do

A signed JWT, made with the key the account signs its id tokens with
(`identity/keys.py`) and checked with the public keys at
`<account>/oauth/jwks`. The service needs no secret of the portal and no
call to it.

```
header  {"alg": "RS256", "typ": "uos-ticket+jwt", "kid": "..."}
claims  {"iss": "https://account.ultraos.eu",
         "aud": "https://ai.ultraos.eu",
         "sub": "<who this is, to this service only>",
         "iat": 1798106400, "exp": 1798110000, "jti": "...",
         "ent": {"ai.cloud": true, "ai.allowance": 4500, "ai.period": "2026-12-24"}}
```

- **`ent` carries only the service's own keys**, the ones that begin with
  its name. The relay does not learn that somebody has an AI plan.
- **`sub` is a subject for this service alone.** The account can make one
  (`provider.subject`, the client's `sector`), but **a client marked
  `trusted` gets the subject all of ours share**. For `chatcube` it must not:
  the relay could tell that two of its ids are one person's account, and
  which. Register the ticket services with a sector of their own and
  untrusted.
- **`keys.sign` writes `"typ": "JWT"` always.** It needs a parameter, or an
  id token and a ticket cannot be told apart by their header.

**What a service checks, every time, in this order:** `alg` is RS256 (never
what the token asks for), `typ` is `uos-ticket+jwt`, the signature with the
key of that `kid`, `iss`, `aud` is *this* service, `exp` (60 seconds of
leeway). Anything wrong: `401 invalid_ticket`; the application gets a new
one and tries **once** more. The key set is kept for an hour and fetched
again for an unknown `kid`, at most once a minute.

**A ticket lives up to an hour after a refund.** That is the price of not
asking the portal at every request, and it is accepted: an hour of AI is
bounded by its allowance.

**In an application** a ticket is kept in memory, never on disk, and never
in a log.

## 7. What an application links and shows

### 7.1 `UltraAccountCore`: the calls

Proposed additions, in the shape the header has today:

```cpp
// The person's entitlements, as the account said it last.
struct Entitlements {
    std::map<std::string, UltraCanvas::JSONValue> values;
    std::vector<PlanState> plans;          // product, name, state, ends, renews
    std::vector<std::string> settingUp;
    std::string plansUrl;
    int64_t askedAt = 0;
    bool fromCache = false;

    // The registry's default (§3) for a key that is not there.
    int64_t Number(const std::string& key) const;
    bool    Allows(const std::string& key) const;
    bool    Has(const std::string& key, const std::string& item) const;   // a list
};

// Never blocks, never touches the network: the last answer kept on disk, or
// the defaults. What a window asks while it draws.
Entitlements CachedEntitlements();

// Asks the account when the last answer is older than `refresh_after`, or
// when `now` says so. Blocks: for a worker thread.
Result<Entitlements> CurrentEntitlements(bool now = false, const HttpCall& call = UltraNetCall());

// A ticket for one service, from memory while it is good for five more
// minutes. Blocks. "signed_out" without a session.
Result<std::string> ServiceTicket(const std::string& service, const HttpCall& call = UltraNetCall());

// The page where a plan is bought, for this account; empty where this
// platform may not offer one (§7.4).
std::string PlansUrl(const std::string& product);
bool OffersAllowed();

// After the browser was opened: asks every 3 seconds, later every 15, until
// `key` changed or `cancelled` says so. The answer to "did it work?".
Result<Entitlements> WaitForPlan(const std::string& key, const std::function<bool()>& cancelled);
```

- **The cache** is `entitlements.json` beside `session.json`, readable by the
  owner only, shared by all applications like the session. It names the
  account it is for and is thrown away when that changes or signs out.
- **Offline**, a plan counts until its `ends`; the free entitlements always.
  After that the defaults. No other "phone home" rule.
- **When to ask:** at the first use of a feature that needs a plan, when the
  settings page opens, after a service refused, and after buying. Not at the
  start.
- `Client` gets the calls underneath (`GetEntitlements(token)`,
  `GetServiceTicket(token, service)`, `CreateStorageCredentials(...)`), so a
  test answers them from a map as today.

### 7.2 `UltraAccountUI`: the one dialog

`ShowPlanDialog(parent, {product, reason, freeWay})` - the same window in
every application, over the window it comes from (`config.parentWindow`,
`CenterOnParent`):

| State | Shows | Buttons |
|---|---|---|
| Nobody signed in | the reason, the plans with prices | *Sign in*, *Create an account*, *Not now* |
| Signed in, no plan | the same | a plan's *Buy in the browser*, *Not now* |
| The browser is open | *Waiting for the payment* | *Open again*, *Cancel* |
| Bought, being set up | *Your storage is being made ready* | *Close*: it goes on without the window |
| Done | what works now | *Continue*: **does the thing the person wanted** |
| The payment failed | until when it still works | *Pay in the browser* |
| No network | what works without | *Try again* |

- `reason` is a sentence of the application's: *This file is 300 MB. Without
  a plan, ChatCube sends up to 64 MB.* `freeWay` is what can be done without
  paying (*Send a link from another drive*); **an offer without a free way
  out is only for what has none.**
- Prices come from `/v1/plans`. If they cannot be had, the dialog says
  *Prices are on the web page* - never an old number out of the source.
- `PlanSettingsRow(product)` is the line for a settings page: the plan, its
  state, how much is used, *Manage*.

### 7.3 In a feature

```cpp
// In the window: no network, so it can be asked while drawing.
const auto have = UltraAccount::CachedEntitlements();
if (fileSize <= have.Number("chatcube.file_bytes")) { Send(path); return; }

UltraAccount::ShowPlanDialog(window, {.product = "storage",
    .reason = Tr("This file is too large to send without a plan."),
    .onGranted = [=] { Send(path); }});
```

The check in the window is a courtesy, so that nobody uploads for an hour to
be refused. The service refuses in any case, and **that refusal is handled
like the check**: it may come at any time, as the last answer can be an hour
old.

### 7.4 iOS, Android, the browser build

- **iOS:** `OffersAllowed()` is false and `PlansUrl()` empty. A feature that
  needs a plan says what it is (*Meetings are part of ChatCube Enterprise*)
  with no price, no button and no address. Being signed in and using a plan
  bought elsewhere works. Decided in `UltraAccountCore`, in one place, by
  `ULTRACANVAS_IOS`.
- **Android:** the same, until Google's rules have been read for the build
  that goes to Play.
- **The browser build** (`EMSCRIPTEN`) has no loopback sign-in and is without
  plans at first.

### 7.5 The shared session, from more applications

ChatCube, UltraFiler and every UltraAI application now read
`session.json`. Its rules hold: `CurrentSession()` and nothing else reads or
renews it - a refresh token used twice signs out **every** application of
the machine.

## 8. UltraCloud Storage and UltraFiler

### 8.1 The service

A Nextcloud of our own, at an address of its own. Why: `UltraCloud`'s
`NextcloudProvider` already lists, uploads large files in parts, deletes,
renames, makes share links with a password and an end date, and says how
full the space is; and Nextcloud takes a quota per user through its API and
refuses the upload over it with 507, which `UltraCloud` already reports as
`ResultCode::StorageFull`.

Set up without: registration, sharing by the user's name (nobody finds
anybody), the app shop, the web office, federation. Each user's name is the
account's subject for `storage`, never the e-mail address.

### 8.2 Making the space, and signing in

1. The first call of `storage-credentials` - not the sign-up - makes the
   user, with a random password nobody keeps, and the quota of
   `storage.bytes`.
2. It returns an **app password for this one application on this one
   machine**, which the person can take back on the account's page.
   `NextcloudProvider` signs in with a user name and a password today, so
   nothing changes in it. Signing in to WebDAV with the account's own token
   is reported not to work reliably in Nextcloud, and rule 4 forbids it.
3. The application keeps it as any other account's, in `UltraCloud`'s
   `ISecretStore`.

**To be tried first** (phase 0): how the portal, as Nextcloud's
administrator, gets an app password for a user. The likely ways are signing
in once with the random password and asking for one, or a small Nextcloud
app of ours. The rest of this section does not depend on which.

**The provisioner** `storage`: `apply` sets the quota
(`PUT /ocs/v1.php/cloud/users/<user>`, `key=quota`, `value=<bytes>`), and
does nothing for a user without a space yet. `erase` deletes the user with
the files, when the account is erased - after the 90 days a closed account
has, not when it is closed.

### 8.3 The provider

`UltraCloudProvider`, id `ultracloud`, derived from `NextcloudProvider`: name
*UltraCloud*, `needsServerUrl` false. It is not in the *Add account* list:
it is there by being signed in.

`UltraCloud` is a module and may not depend on `Apps/UltraAccount`, so the
connection between the two is a small library beside the client:

```cpp
// UltraAccountCloud: the account's drive in this application's UltraCloud.
// Finds it, or asks the account for a password and adds it. Blocks.
UltraCloud::Result EnsureUltraCloudAccount(UltraCloud::CloudService& service, std::string& accountId);
```

A 401 from the storage (the password was taken back) makes it ask for a new
one, once.

### 8.4 UltraFiler

| Where | What |
|---|---|
| *Cloud Storage* in the tree | the drive *UltraCloud*, when somebody is signed in; else a pale line *UltraCloud - sign in* that can be hidden for good |
| the drive's status line | *3.2 GB of 5 GB* and *Get more storage* (`GetUsage`) |
| `StorageFull` - today *delete files there or get more storage* in the log and the message | for the provider `ultracloud`: the plan dialog with this file's size as the reason. For every other provider: as today |
| copying a folder | adds up the sizes first and says before starting that it will not fit |
| *Settings > UltraCloud* | `PlanSettingsRow("storage")`, *Remove this drive* |

*Get more storage* on a full Dropbox must not offer our plan: the person's
files are at Dropbox.

### 8.5 Over the limit

A plan ends, the quota falls to the free amount, and Nextcloud refuses new
files by itself; reading and deleting go on. Then, by `plans maintain`: a
mail on the day, on day 60 and on day 83, and on day 90 the account is put
on a list. **What is deleted, and whether by itself, is decision 5 of the
concept.** Until it is made, the list is shown to the operator and nothing is
deleted.

## 9. ChatCube with UltraCloud

### 9.1 What it is

With `chatcube.cloud`, a file goes **once, encrypted, into the sender's own
UltraCloud**, and the message carries where it is and the key. Without it,
or to somebody who is online for a small file, everything stays as it is:
parts of 32 KiB, sealed, for every receiver (`DirectProvider.cpp`, *file* and
*chunk*).

| Goes through the cloud | Goes as today |
|---|---|
| a file over 64 MiB | a file to one person who is reachable directly |
| any file to a group over 4 people | everything when the switch is off |
| any file over 1 MiB to somebody who is offline | everything up to 64 MiB when the cloud is full or does not answer |

### 9.2 Sending

1. A new random key for this file. The file is encrypted **in segments** of
   64 KiB, each with its number and *is this the last one* authenticated, so
   that it can be written and read as a stream, a missing end is noticed, and
   2 GB never lie in memory. libsodium's `secretstream` does exactly this.
   *Today `DirectProvider::SendMedia` reads the whole file into memory
   (`ReadWholeFile`) and hashes it there, and the receiver does the same;
   both have to become streams first.*
2. `CloudService::UploadAndShare` into the folder `ChatCube`, under a random
   name: neither the real name nor its ending is seen by the server.
3. The *file* body as today, `parts` 0, with:

```json
"cloud": {"url": "https://.../s/<random>", "key": "<32 bytes, base64>",
          "alg": "secretstream-xchacha20", "size": 314573824}
```

The body travels sealed like every message, so only the receivers have the
key. `size` and `sha256` stay those of the real file, and the preview
picture goes in the body as now: a video has its picture before it is
fetched.

### 9.3 Receiving

- **No account and no plan are needed**: the address opens for whoever has it.
- Pictures up to 10 MB come by themselves; everything else when it is
  touched (*Download, 300 MB*). A download goes on after a break
  (`SetThreadDownloadContinues`).
- **Only addresses `https://` on the hosts of our own storage are fetched
  without asking.** For any other host the person is asked first: else a
  message could make every receiver's computer call an address of the
  sender's choice.
- Never opened or shown before the last segment has been checked.

**A ChatCube from before this** gets a *file* body with 0 parts and shows a
file that never arrives. So for one version: files that also go the old way
(up to 64 MiB) do, unless the receiver's ChatCube has said it knows `cloud`.
Larger ones are sent with the text *Update ChatCube to receive this file*.
How ChatCube says what it knows is to be taken from the work on the protocol
that was open when this was written
([#1634](https://github.com/ULTRA-OS-Project/UltraCanvas/pull/1634)).

### 9.4 Automatic

1. Bought from ChatCube: `WaitForPlan("chatcube.cloud")`, then
   `EnsureUltraCloudAccount`, then **the file the person wanted to send is
   sent**.
2. Bought elsewhere: the next time ChatCube asks for the entitlements, it
   connects by itself and says once: *Large files now go through your
   UltraCloud.* [*OK*] [*Settings*]
3. *Settings > Cloud*: a switch, how much ChatCube uses, *Delete files older
   than ...* (off), and that the files are encrypted before they leave.

Deleting a message *for everyone* deletes its file. When the plan ends,
sending goes back to today's way, and what was sent can still be fetched as
long as it is stored.

**What the storage knows**: how large, when, and which address fetched it.
Not what, not its name, not for whom.

### 9.5 Later

A backup of the chats, encrypted with the recovery key, in the same folder;
history on a second computer. Neither is promised by the plan's page until
it is there.

## 10. ChatCube Enterprise

### 10.1 The plan reaches the relay

| Call | |
|---|---|
| `PUT /v1/plan` `{"ticket": "..."}` | the relay checks it (§6) and keeps, for this ChatCube ID, the entitlements and until when. ChatCube sends it at sign-in and before it runs out |
| `DELETE /v1/plan` | forget it |
| `GET /v1/meeting-server` | `{available, plan_needed}`; a relay without meetings answers `available: false`, and ChatCube then shows no button |

- **One seat, one ChatCube ID at a time:** the relay keeps the ticket's `sub`
  and refuses a second id for it within a day (`409 seat_in_use`), or one
  seat serves the whole company.
- **A relay somebody else runs** checks tickets only if its operator names
  our account in its settings (`CHATCUBE_PLAN_ISSUER`). A relay of one's own
  may offer its own meetings for nothing: it is their server.

### 10.2 A meeting

| Call | Who | |
|---|---|---|
| `POST /v1/meetings` `{conversation?, title, starts_at?}` | `chatcube.meetings`, else `403 plan_required` | `{id, link}` |
| `POST /v1/meetings/<id>/join` | a member of the conversation, or the link | `{server, token, role}`; `410` when it is over |
| `POST /v1/meetings/<id>/end`, `/remove` `{user}` | the host | |
| `GET /m/<id>` | a browser | the guest's page: a name, camera and microphone, join |

The relay signs LiveKit's own token with LiveKit's key: which room, who, what
they may send, until when. `meeting_people` and `meeting_minutes` are the
room's limits. The media server is never given a ChatCube ID, only a random
name for this meeting; the names shown travel encrypted.

**The host's plan counts, not the guests'.** If the host leaves, the meeting
goes on until its time is over.

### 10.3 Encryption

Meetings are end-to-end encrypted with LiveKit's own frame encryption. The
key is random, for one meeting, and reaches members inside a sealed ChatCube
message; a guest's is in the link **after the `#`**, which a browser does not
send to the server. Somebody removed: a new key, before the next picture is
sent. Recording on a server is impossible this way, and that is right.

### 10.4 In ChatCube

The camera button of a group, which has no call today (`CanCall()` is false
for a group), starts a meeting or shows the plan dialog (`product:
"chatcube"`). Whoever may only join sees *Join*, never an offer. A window
with tiles, the speaker large, screen sharing, the list of people, *Mute all*
for the host.

**To be tried first** (phase 5, two weeks): LiveKit's C++ client brings a
WebRTC of its own beside UltraRTC's libdatachannel, needs Rust to build, and
has to run on Windows, Linux, macOS, Android and iOS. The question is size
and symbols, not whether it works. If it does not fit: ChatCube shows the
guest's web page in a window for the first version.

### 10.5 Seats

`/organisation/` on the web. In ChatCube only *Settings > Plan*: *A seat of
Muster GmbH until 24 December 2027*. The seat's `storage.bytes` are the
person's; when the seat goes, §8.5 applies to what is over the free amount.
That company files then lie in a person's own account is said on the page
where seats are given.

## 11. UltraAI Cloud

### 11.1 The gateway

`Server/UltraAIGateway`, a FastAPI service like `Server/UltraAIModelServer`
and the relay, at an address of its own. It speaks OpenAI's wire format,
because `UltraAI/adapters/openai` does already, with any `baseUrl`:

| Call | |
|---|---|
| `POST /v1/chat/completions` (also as a stream) | chat, translation, reading pictures |
| `POST /v1/embeddings` | |
| `POST /v1/audio/transcriptions` | |
| `POST /v1/audio/speech` | when a voice is offered |
| `GET /v1/models` | what this plan may use |
| `GET /v1/usage` | `{"used_percent": 37, "renews": "2027-01-24", "by_capability": {...}}` |

**Models are named by what they are for** - `ultra-chat`, `ultra-chat-large`,
`ultra-translate`, `ultra-transcribe` - and the gateway's configuration says
which host and model that is today. A host that raises its prices or stops
is changed in one file, and no application is touched.

### 11.2 One request

1. Check the ticket (§6). Without one: `401`.
2. `ai.cloud`, the capability and the model group: else `403 plan_required`.
3. **Reserve** the most this request can cost - the input counted, the output
   at `max_tokens` (set when missing, and capped) - in one transaction. If
   used + reserved is over the allowance: `402`,
   `{"error": {"type": "insufficient_quota", "renews": "2027-01-24"}}`.
   The adapter reports exactly this as `ErrorCode::QuotaExceeded` already.
4. Pass it on. The host's key is the gateway's and appears in no answer.
5. **Settle** with what the host says it cost; a stream that broke off, with
   what had come. A reservation older than ten minutes is released.

**The allowance** is in thousandths of a euro *at our cost*, so that a large
model and a small one use up the same bar fairly. The month begins on the day
of the first payment (`ai.period` in the ticket), and what is left is not
carried over. Two applications at once share one allowance: that is why it
is reserved, not only counted.

**Kept:** the subject, the day, the capability, the model, the counts, the
cost. **Never:** a prompt, an answer, a file - in no log and in no error
report, and a test sends a marked prompt and looks for it.

**Also:** requests at once per person (4), requests a minute, a size limit
for a request, and one switch for a whole-day limit on what the gateway may
spend at the hosts altogether. The last one is what a mistake costs at most.

### 11.3 In UltraAI

1. **A credential that changes.** `ProviderConfig` has a fixed `apiKey` or a
   vault entry, and the OpenAI adapter looks it up once and keeps it
   (`ResolveKey`, `keyResolved_`). A ticket lasts an hour. Add
   `std::function<std::string(bool renew)> credential` to `ProviderConfig`,
   asked at every request, and once more with `renew` after a 401. Every
   network adapter gains by it.
2. **A provider `ultraai-cloud`** for `textllm`, `translator`,
   `visionanalyzer`, `speechtotext`, `embeddings`: the OpenAI adapter with the
   gateway's address and that credential. It is not in the list of local
   providers, so `IsLocalProvider` is false and the routing never takes it by
   itself. Nothing to change there.
3. **UltraAI must not depend on the account.** The application (or
   `UltraAccountAI`, a small library beside the client) hands the credential
   in: `RegisterUltraAICloud([](bool renew) { return ...ServiceTicket("ai"); })`.
4. **The choice must be the machine's.** Which provider serves a capability is
   kept in the UltraAI application's own `config.ini`, and only that
   application calls `SetDefaultProvider`. Choosing *cloud* there changes
   nothing in UltraClipboard. The choice moves into the module: a shared
   `routing.json`, read by `ResolveProviderId` between its steps 1 and 2.
   **This is a gap for local providers too**, and worth closing first.

### 11.4 In the applications

- After buying, UltraAI asks once: a list of the services with *On this
  computer* / *UltraAI Cloud*. Nothing is ticked for the person.
- **Where a request goes is visible** next to the button or in its tooltip:
  *with UltraAI Cloud* / *on this computer*.
- `QuotaExceeded`: *This month's UltraAI Cloud is used up. It starts again on
  24 January.* [*Use this computer*] [*Larger plan*]. **Never switched
  silently**, in neither direction: one way costs quality, the other sends
  data out.
- At 80 % one line in UltraAI's own window; nowhere else.
- Files marked confidential, and everything in UltraPassword, never go to the
  cloud, whatever is chosen.

## 12. Checklists

**An application that uses a plan**

- [ ] The key is in §3, with its default.
- [ ] Links `UltraAccountCore` when there is one, and builds and works
      without (`if(TARGET UltraAccountCore)`, as UltraStore does).
- [ ] `CachedEntitlements()` in the window, everything else on a worker.
- [ ] The service's refusal shows the same dialog as the check.
- [ ] After buying it goes on with what the person wanted to do.
- [ ] A line in the settings; a free way out in the dialog.
- [ ] Nothing changes for whoever has no account, tested by deleting
      `session.json`.
- [ ] Nothing offered on iOS.
- [ ] The privacy declaration names the service (`Docs/Legal/Privacy/`).
- [ ] Texts in every language; an entry in `changelog.d/`; the application's
      document.

**A service behind a plan**

- [ ] Checks the ticket as in §6 with the five wrong ones of §13, or has a
      provisioner.
- [ ] Refuses with `plan_required` (403) or `insufficient_quota` (402), and a
      text for a person.
- [ ] Knows the person by its own subject only; no e-mail address, no name.
- [ ] Says what happens when the plan ends, and does it.
- [ ] Erases when the account is erased.
- [ ] A limit on what it can cost us in a day.
- [ ] Its own privacy declaration.

**A new plan or bundle:** a row on `/operator/plans/`. If it needs code, a
rule of §1 was broken somewhere.

## 13. Tests

| What | Where |
|---|---|
| Merging grants; a plan that ended, was refunded, charged back; the last day and the day after | portal, `tests/test_plans.py` |
| A storage order does not end an AI subscription | the same |
| Every size of storage plan switches on `chatcube.cloud`; saving one without it warns | the same |
| Five seats can be bought through Stripe, and their renewal costs five seats | the same - neither is so today (§4.4) |
| `changed()` runs for each cause in §4.2, and when a period ends on its own | the same |
| The provisioner fails: the payment stands, the job is repeated | the same |
| Tickets refused: another service's, one that ran out, an id token, `alg: none`, a key that is not ours | portal, relay and gateway, each |
| A stranger's token gets no entitlements | portal |
| Entitlements from the cache, offline, after `ends`, for another account | `UltraAccountClientTests` |
| Two requests at once at 99 % of the allowance: one is refused | gateway |
| The marked prompt is in no log | gateway |
| A file cut off at the end, two segments exchanged, a wrong key | ChatCube Direct's tests |
| The whole way: buy with the test provider, upload, go over the limit, end the plan | by hand at the end of each phase, with the test provider, which exists |

## 14. Order of work

Each line is a pull request that is of use by itself.

| | What | Needs |
|---|---|---|
| **1a** | `plans/` from `storage/`, with the migration, the operator's page, `/v1/plans` | |
| **1b** | `/v1/me/entitlements`, tickets, `plans maintain` | 1a |
| **1c** | `UltraAccountCore`: entitlements, cache, tickets | 1b |
| **1d** | `UltraAccountUI`: the dialog and the settings row; plans in the UltraAccount window | 1c |
| **2a** | *Try:* Nextcloud, app passwords, quota by script | |
| **2b** | The storage provisioner, `storage-credentials` | 1b, 2a |
| **2c** | The provider `ultracloud`, `UltraAccountCloud`, UltraFiler | 1d, 2b |
| **3a** | ChatCube: files as a stream, encrypted in segments | |
| **3b** | ChatCube: sending and receiving through the cloud, *Settings > Cloud* | 2c, 3a |
| **4a** | UltraAI: the changing credential; the machine's own choice of provider | |
| **4b** | `Server/UltraAIGateway` | 1b |
| **4c** | `ultraai-cloud`, the choice after buying, `QuotaExceeded` in the applications | 1d, 4a, 4b |
| **5a** | Organisations, seats, the renewal amount, `change_recurring`, VAT ids | 1a |
| **5b** | *Try:* LiveKit's C++ client beside UltraRTC | |
| **5c** | The relay's calls, meetings in ChatCube, the guest's page | 1b, 5a, 5b |

**2a, 3a, 4a and 5b need none of the others** and can start at once.
3a and 4a are worth having even if no plan is ever sold.
