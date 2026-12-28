# The Ultra AI Pool server

Universities and schools that cannot pay for AI ask questions; computers and
AI APIs that people lend answer them, free of charge. This is the server in
the middle: a small [FastAPI](https://fastapi.tiangolo.com/) service on
SQLite that

- takes **offers**: a person's computer with a model on it, or an AI API the
  person has access to. The offering side is UltraAI (Settings > Ultra AI
  Pool > Share this computer, or the library `UltraAI/pool`, see
  [`Docs/Modules/UltraAI/Pool.md`](../../Docs/Modules/UltraAI/Pool.md));
- gives approved **institutions** a daily allowance of tokens and access keys
  for their students;
- hands each question to a computer that is free, and the answer back word by
  word;
- shows **what is connected and where** the offers and the users are.

Nothing is bought, earned or owed: a donor gets no credits, an institution
pays nothing. A person, the administrator, approves donors and institutions.

## Contents

- [The pages](#the-pages)
- [Setting up a university](#setting-up-a-university)
- [Who gets a question](#who-gets-a-question)
- [What is kept, and what is seen](#what-is-kept-and-what-is-seen)
- [What the pool cannot promise](#what-the-pool-cannot-promise)
- [Asking the pool from a program](#asking-the-pool-from-a-program)
- [API](#api)
- [Settings](#settings)
- [Running](#running)

## The pages

| Page | For | |
|---|---|---|
| `/` | everybody | computers, AI APIs, tokens a second and answers today; the world map with the offers and the institutions; the last 24 hours; the models offered |
| `/chat` | students and teachers | asks with an access key; runs in a phone's browser, loads nothing from anywhere else |
| `/manage` | the administrator, and an institution's manager | approve and suspend donors and institutions, invitations, allowances, access keys, usage, reports |

`/` and `/chat` are in English, French, Spanish, Portuguese and Arabic, by the
browser's language or as chosen. `/manage` is in English.

## Setting up a university

1. The university applies (`POST /v1/pool/institutions`, or the
   administrator adds it on `/manage`). An application starts with 2,000,000
   tokens a day.
2. The administrator approves it, sets its daily allowance, and passes the
   manager token, which is shown once, to whoever manages it there.
3. The manager opens `/manage` with that token, and makes access keys: one per
   course or per student, up to 500 at a time, each with its own daily limit
   if wanted. A key reads `UAP-XXXX-XXXX-...`, without letters that look
   alike, so that it can be handed out on paper.
4. Students open `/chat`, type the key once and ask.

A manager may also write the text every conversation of the institution starts
with ("Answer at the level of first-year engineering students").

## Who gets a question

- An offer answers nobody before it has answered a **test question** (a sum
  of two numbers), and again every six hours. Three wrong answers in a row
  suspend the donor until the administrator looks.
- Of the questions that wait, the one of the institution with the **fewest
  answers running** goes first: a large university does not keep a small one
  waiting.
- Of the computers that are free, have the model and take a question of that
  length, the **fastest** gets it. The speed is measured here, never taken
  from the computer.
- A computer that drops a question before its first word loses it to another
  one, three times at most. After the first word the student is told that the
  answer broke off.
- An AI API answers only institutions that allow it: the question then also
  reaches that service's provider. It starts switched on for a university and
  off for a school, because an AI company's terms often exclude children; the
  institution's manager or the administrator changes it.

## What is kept, and what is seen

- **Questions and answers are never written down**, not even in a log: they
  are in memory until the student has the answer. What is counted is who gave
  and who received how many tokens on which day. So that a report can be
  followed, each answer's donor, access key, model and length - not its text -
  are kept for 30 days.
- **The donor's computer sees the question.** It is not told who asks: not the
  person, the institution nor the key. E-mail addresses and telephone numbers
  written with a `+` are taken out first. Names are not recognised; the chat
  page asks people not to write them.
- **Donors on the map** are shown to about 100 km (a degree), without a name,
  and only when they agree. Institutions are shown to about 10 km with their
  name. Nothing finer is kept.
- Tokens and keys are kept as hashes.
- A donor who leaves is deleted. The answers they gave stay in the
  institutions' counts, with nobody's name on them.

## What the pool cannot promise

- A donor could change what their computer answers. The test questions find a
  broken computer, not a person who means harm: that is what the approval, the
  students' *Report this answer* (which leads to the donor, not to the text)
  and *Suspend* are for. A pilot is best started with donors you know.
- The donor could read a question. Do not use the pool for anything
  confidential: patients' data, examination papers.
- It answers chat questions in text. No pictures, files or embeddings.

## Asking the pool from a program

It speaks OpenAI's API, so programs that let you set the address work with an
access key. In UltraAI: a chat endpoint with the provider `openai`, the pool's
address **without** `/v1` as the base URL, and the access key as API key. The
model `auto` takes the fastest that is free.

```
curl https://pool.example.org/v1/chat/completions \
  -H "Authorization: Bearer UAP-..." -H "Content-Type: application/json" \
  -d '{"model": "auto", "stream": true, "messages": [{"role": "user", "content": "Why is the sky blue?"}]}'
```

## API

Errors are `{"error", "error_description"}` with a 4xx or 503 status; under
`/v1/chat` and `/v1/models` they have the shape OpenAI's clients read.

For everybody:

| | |
|---|---|
| `GET /v1/pool/status` | what is connected, the last day, the map |
| `POST /v1/pool/donors` | offer a computer or an API: `{name, contact?, country?, place?, latitude?, longitude?, on_map?, invite?}` → `{donor, token}`; the token is shown once |
| `POST /v1/pool/institutions` | apply for a university or school |
| `GET /healthz` | |

For a donor's program (`Authorization: Bearer uapd_...`):

| | |
|---|---|
| `GET` / `PUT` / `DELETE /v1/pool/donor` | the donor's own entry, and leaving |
| `POST /v1/worker/connect` | `{computer, offers, slots, hardware}` → `{session, status, ...}` |
| `POST /v1/worker/poll` | `{session}` → `{job}`, or 204 after 25 seconds without one |
| `POST /v1/worker/jobs/{id}` | `{session, part?, text?, done?, error?}` → `{go_on}` |
| `POST /v1/worker/disconnect` | `{session}` |

The computer always asks; the pool never connects to it, so a donor opens no
port and needs no change to a router.

For those who ask (`Authorization: Bearer UAP-...`):

| | |
|---|---|
| `GET /v1/models`, `GET /v1/model/info` | the models that can answer now |
| `POST /v1/chat/completions` | text, streamed or not |
| `GET /v1/pool/key` | the key's institution and what is left today |
| `POST /v1/pool/reports` | `{answer, note?}` |

For the administrator, and where marked * for an institution's manager
(`Authorization: Bearer uapm_...`) within its own institution:

| | |
|---|---|
| `GET /v1/manage/whoami` * | |
| `GET /v1/manage/donors`, `POST .../donors/{id}/approve` \| `suspend`, `DELETE .../donors/{id}` | |
| `GET` / `POST /v1/manage/invites`, `DELETE .../invites/{id}` | an invitation lets its holder in without waiting |
| `GET` / `POST /v1/manage/institutions`, `POST .../{id}/approve` \| `suspend` \| `manager-token`, `DELETE .../{id}` | |
| `GET` / `PATCH /v1/manage/institutions/{id}` * | a manager does not raise the allowance |
| `GET` / `POST .../{id}/keys` *, `DELETE .../{id}/keys/{key id}` * | |
| `GET .../{id}/usage` * | |
| `GET /v1/manage/reports`, `POST .../reports/{id}/close` | |

## Settings

From the environment (`deploy/ultraai-pool.env.example`):

| Variable | Default | |
|---|---|---|
| `ULTRAAI_POOL_ADMIN_TOKEN` | — | the administrator's token; without it `/manage` answers 503 |
| `ULTRAAI_POOL_DB` | `ultraai-pool.sqlite3` | the database |
| `ULTRAAI_POOL_HOST`, `_PORT` | `127.0.0.1`, `8795` | where the service listens (behind nginx) |
| `ULTRAAI_POOL_OPEN_APPLICATIONS` | `1` | `0`: donors join with an invitation only, and only the administrator adds institutions |
| `ULTRAAI_POOL_SYSTEM_PROMPT` | a study assistant | what every conversation starts with |
| `ULTRAAI_POOL_REDACT` | `1` | take e-mail addresses and telephone numbers out of the questions |
| `ULTRAAI_POOL_MAX_OUTPUT_TOKENS` | `2048` | the longest answer |
| `ULTRAAI_POOL_ACTIVE_PER_KEY` | `2` | questions one key asks at a time |
| `ULTRAAI_POOL_MAX_WAITING` | `200` | questions that wait; past it the pool says it is busy |
| `ULTRAAI_POOL_WAIT_SECONDS` | `180` | how long one waits |

One process serves a pool: the connected computers are in its memory. When it
starts again, the computers come back by themselves within a minute.

## Running

```
python3 -m venv .venv && .venv/bin/pip install -e '.[test]'
.venv/bin/python -m pytest -q
ULTRAAI_POOL_ADMIN_TOKEN=... .venv/bin/ultraai-pool
```

`deploy/` has the systemd unit, the nginx site (nothing buffered, so an answer
arrives word by word; no access log, so nobody's address is kept) and the
environment file to fill in. It needs a small machine only: the models run on
the donors' computers.

`tests/test_share.py` runs UltraAI's own worker against the server. It needs
the program `ultraai_pool_share` from an UltraAI build with tests
(`ninja ultraai_pool_share`) and is skipped without it.

`ultraai_pool/web/world.svg` is Natural Earth's land, drawn by
`tools/make_world.py`; see `THIRD_PARTY_LICENSES.md`.
