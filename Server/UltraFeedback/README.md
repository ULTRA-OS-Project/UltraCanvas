# The UltraFeedback service

What the people using ULTRA OS tell the project, in one HTTPS service: the
**error reports**, the **feature wishes**, the **proposals** for more apps
and services, and the **inquiries about programming work** - about any ULTRA
OS app, the framework or one of its libraries. The
[UltraFeedback](../../Docs/UltraFeedback/README.md) app is its window for a
person; UltraFeedback Admin will be the team's. A small
[FastAPI](https://fastapi.tiangolo.com/) service on **MySQL** (PostgreSQL
works too; SQLite for tests and development only) through
[`ultrastore-db`](../UltraStoreDb/README.md). It holds:

- the **products** an item can be about: every app, the framework and each
  library, seeded from `ultrafeedback/products.json` (the app is built with
  the same file as its offline copy). An internal tool - the demo, the test
  harnesses, the staff consoles - is flagged and offered to nobody outside
  the team; the form's last choice is always *Other*, with a name typed in;
- the **items**, each of a kind with its own statuses:

  | kind | statuses | on the board |
  |---|---|---|
  | `error` | new, accepted, clarifying, confirmed, planned, in_progress, shipped, declined, forwarded, duplicate | yes, unless written as private |
  | `feature` | new, accepted, clarifying, under_review, planned, in_progress, shipped, declined, forwarded, duplicate | yes |
  | `proposal` | the same | yes |
  | `inquiry` | new, clarifying, quoted, accepted, in_work, delivered, declined, forwarded | never: between the person and the team |

  What a person reads for them: `accepted` is *Accepted*, `clarifying`
  *Questioned* (the team asked the sender something), `confirmed`
  *Verified*, `declined` *Rejected*, `forwarded` *Forwarded to email* (the
  conversation goes on by email with whoever is in charge; the service
  itself sends no mail);
- the **standard replies**: a text the team sends with one click and the
  status the item takes with it ("Thanks for your feedback entry. We could
  reproduce the problem and will inform you when the bug is fixed." →
  `confirmed`). A dozen come with the service; the team changes, adds and
  removes them (`/v1/admin/replies`), and `POST
  /v1/admin/items/{id}/comments` takes a `status` so the answer and the
  status are one call. A reply's `body` is its English text and `texts` the
  same in other languages, by language tag (`{"de": "Vielen Dank ..."}`;
  the dozen come in every language the applications are translated into,
  from `reply_texts.json`; a database made earlier gets the ones it lacks,
  and a text the team wrote is left alone). An item keeps the `language` its
  sender's app spoke (`POST /v1/items` takes it; only the team reads it),
  and the team's app sends the text in that language;
- each item's **thread**: the comments, the team's answers, the team's
  internal notes (read by the team alone) and every change of status as an
  entry of its own;
- the **votes** (one a person), who **follows** what, and up to which entry
  each person has **read** an item, which is what the app's unread badges
  count;
- the **attachments**: a screenshot, a log. Their names are part of the
  report; their bytes are read by the author and the team only, and are
  always handed over as a download.

- the **people** who wrote something: their account id, the email address
  the account service names for them, and whether they want the team's
  answers mailed. With a mail server set up, an answer of the team (never
  an internal note) is mailed to the item's sender in the item's language
  (`mail_texts.json`), unless they turned that off (`PUT /v1/me/settings`);
  and `POST /v1/admin/items/{id}/forward` mails an item to a colleague with
  the sender as Reply-To and marks it `forwarded`. The address is never
  part of an answer the service gives.

What it never holds: a password or a session. A person signs in once, with
their **UltraAccount**; the app sends that session's access token, and the
service asks the account whose it is (`GET <account>/oauth/userinfo`, the
portal's OpenID Connect - `Server/UltraStorePortal`), believing the answer
for five minutes. What others read beside a person's words is their
display name, never their email.

## Who is asking

| | |
|---|---|
| anyone | reads the products, the public board, an item with its thread, the roadmap. **No sign-in.** |
| a signed-in person | `Authorization: Bearer <UltraAccount session token>`: writes items and comments, votes, follows, reads their own private items and attachments |
| the team | `Authorization: Bearer <staff token>` (the bootstrap admin), or an operator's session from the marketplace service's sign-in, verified with the secret the services share: `admin`, `support` and `reviewer` write, `auditor` reads |

Some fields of a form are private whatever the item is: `system` (what the
machine reported about itself), `output` (a log), `contact` and `budget`.
The author and the team read them; the board does not.

The API is listed at the top of [`ultrafeedback/app.py`](ultrafeedback/app.py).

## Running it

```
python3 -m venv .venv
.venv/bin/pip install -e ../UltraStoreDb -e .
ULTRAFEEDBACK_STAFF_TOKEN=... .venv/bin/ultrafeedback
```

| variable | |
|---|---|
| `ULTRAFEEDBACK_DB` | the database URL; `sqlite:///ultrafeedback.sqlite3` when unset |
| `ULTRAFEEDBACK_HOST`, `ULTRAFEEDBACK_PORT` | `127.0.0.1`, `8795` |
| `ULTRAFEEDBACK_ACCOUNT_URL` | the account (the portal's issuer, `https://account.ultraos.eu`) the tokens are checked with |
| `ULTRAFEEDBACK_ACCOUNT_CACHE_SECONDS` | how long an answer of it is believed (300) |
| `ULTRAFEEDBACK_STAFF_TOKEN` | the team's bootstrap token |
| `ULTRAFEEDBACK_OPERATOR_SESSION_SECRET` | the secret the operator sessions are signed with; empty: only the staff token |
| `ULTRAFEEDBACK_ATTACHMENT_DIR` | where attachments are kept; empty: none are taken |
| `ULTRAFEEDBACK_MAX_ATTACHMENT_MB`, `ULTRAFEEDBACK_MAX_ATTACHMENTS` | 10 MB each, 8 an item |
| `ULTRAFEEDBACK_SMTP_URL`, `ULTRAFEEDBACK_MAIL_FROM` | the mail server (`smtp://user:password@host:587`, `smtps://...:465`) and the sender's line; no URL: no mail is sent |
| `ULTRAFEEDBACK_ITEMS_PER_HOUR`, `ULTRAFEEDBACK_COMMENTS_PER_HOUR` | what one person may write: 20, 60 |

`deploy/` has the systemd unit, the environment file and the nginx location
(`/feedback/` beside the store's services).

## Tests

```
.venv/bin/pip install -e '.[test]'
.venv/bin/python -m pytest -q
```

They run on SQLite always, and on PostgreSQL and MySQL too when
`ULTRAFEEDBACK_TEST_PG_URL` and `ULTRAFEEDBACK_TEST_MYSQL_URL` name one each
(CI runs all three, `.github/workflows/ultrafeedback.yml`).
