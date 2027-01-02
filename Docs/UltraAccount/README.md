# UltraAccount

## Overview

UltraAccount is the one account a person has across ULTRA OS: the store's
purchases, UltraAuthenticator's recovery from a forgotten master password,
and next cloud storage (UltraCloud) and the paid AI services (UltraAI). It
ships as `Apps/UltraAccount`, a small window built from UltraCanvas
elements, and as `UltraAccountCore`, the client every application that
needs the account links.

- Version: its own, from the first line of
  [`Docs/UltraAccount/CHANGELOG.md`](CHANGELOG.md). `--version` prints it.
- Service: the UltraStore portal
  ([`Server/UltraStorePortal`](../../Server/UltraStorePortal/README.md),
  *One sign-in for every service*), which keeps the accounts and is an
  OpenID Connect provider. The default is `https://account.ultraos.eu`;
  `--service URL` names another issuer (an installation that keeps the
  account under the store's root: the store's root; an `http://` address
  only on `127.0.0.1` / `localhost`, for development).
- Files: `session.json` in UltraAccount's data folder
  (`%APPDATA%\UltraAccount\`, `~/Library/Application Support/UltraAccount/`,
  `$XDG_DATA_HOME/UltraAccount/` or `~/.local/share/UltraAccount/`;
  `UltraCanvasDataFolder.h`), written owner-only: the account it came from,
  the access token and until when it is good, the refresh token, and the
  account's id, email and name. `session.json.lock` beside it lets one
  application at a time renew the tokens.

## Signing in is the browser's

The window never asks for the password. **Sign in with the browser** opens
the account in the default browser. Where one or more accounts are signed
in there, the account asks which - *Choose an account*: go on as one of
them, use another, or create one; with nobody signed in it is the sign-in
page. The person then agrees to what UltraAccount may do - *Keep and
remove the recovery keys of your applications* among it - and the account
sends the browser back to a port the application listens on
(`http://127.0.0.1:<port>/callback`). The application exchanges the code it
gets for its tokens: the authorization code flow with PKCE (RFC 8252),
through `UltraNetOAuth2.h`. While the browser is open the window waits,
with *Cancel*; the wait ends by itself after ten minutes.

**Create an account** is the same round trip, started at the account's
sign-up page: register there, open the mailed link **in the same browser**
to confirm the address, allow UltraAccount - and the window shows the new
account, signed in. It works whoever is signed in in the browser already:
the new account is added beside theirs. The window waits half an hour for
this (ten minutes for a sign-in).

The browser cannot always come back by itself - the mail was read on a
phone, the mail program opened another browser, the link was opened after
the half hour. The address is confirmed all the same, the page it is
opened on says so and names the step that is left, and the window says it
too, while it waits and after the wait ended: *Created the account, but
this window did not go on? Choose Sign in with the browser.*

Signed in, the window shows:

- **The name and the email**, and whether the address is verified.
- **Open my account in the browser** - the profile page, where the name and
  the password are changed, the services signed in to are listed and taken
  back, and the account is closed or deleted.
- **Recovery keys** - the applications that left a recovery key with the
  account (UltraAuthenticator's, below), with *Remove*: a removed key can no
  longer be released by a code. The profile page in the browser lists and
  removes them too.
- **Sign out** - this machine: the tokens are given back to the account and
  the session file is removed.

## One sign-in for every application

The session is the machine's, not the window's: UltraAuthenticator (and
next UltraCloud and UltraAI) take it from `session.json` and use the account
without a sign-in of their own. Signing out here signs them out too.

An access token lasts an hour; the refresh token beside it gets the next
one, and is good once - the account answers every renewal with a new pair,
and takes a refresh token offered a second time as stolen and ends the whole
sign-in. So the applications never renew on their own: they call
`UltraAccount::CurrentSession()`, which renews under the lock file and
writes the new pair back. A session the account no longer knows - 90 days
unused, signed out, the password changed - is removed the next time it is
used, and the applications say *sign in with the UltraAccount app*.

## Recovery keys

An application whose data only the person can open - UltraAuthenticator's
vault is encrypted with a key derived from the master password - cannot
have a "forgot password" link of its own: nobody else holds the key. What
it can do is split a **recovery key** in two:

1. half of it stays in the application's own file;
2. half of it is left with the account (`POST <account>/v1/me/recovery-keys`),
   kept there sealed with the portal's escrow key.

On the day the password is forgotten, the application asks the account to
send a six-digit code to its verified email, and the account releases its
half for that code. Neither half opens anything alone: the account never
sees the file, and the file never holds the account's half. Every release
is told to the person by mail and written to the portal's audit log, a code
lasts ten minutes and five tries, at most five codes a day go out for an
account, and a release spends the key: the application turns recovery on
again with a new one. UltraAuthenticator also shows its half once as a
printed **recovery code**, which works without the account and without a
network.

The calls are the portal's (`Server/UltraStorePortal/README.md`, *Recovery
keys*): `GET` / `POST /v1/me/recovery-keys` and
`DELETE /v1/me/recovery-keys/<id>` with the access token (scope
`recovery_keys`); `GET /v1/recovery-keys/<id>`, `POST …/<id>/code` and
`POST …/<id>/release` for whoever holds the key's id, signed in or not -
which is the point on the day the password is gone.

## For an application: `UltraAccountCore`

```cpp
#include "UltraAccountClient.h"

auto session = UltraAccount::CurrentSession();      // renewed when it has run out
if (session) {
    UltraAccount::Client client(session.Value().url);
    auto keys = client.RecoveryKeys(session.Value().token);
    if (keys) { /* keys.Value(): what the applications left with the account */ }
} else if (session.error.code == "signed_out") {
    // Nobody is signed in on this machine: send the person to the UltraAccount app.
}
```

`CurrentSession` may ask the account (a renewal), so call it off the
window's thread where the wait would show. Every call returns `Result<T>`:
the value, or an `Error` whose `code` is the account's (`bad_code`,
`code_sent`, `no_such_key`, `email_not_verified`, `invalid_token`, ...) or
the client's - `network`, `parse`, `signed_out`, and for the browser
sign-in `cancelled`, `timeout` and `denied` - and whose `message` is for the
person. `UltraAccount::Describe(error)` gives one either way.

An application that signs a person in itself (the UltraAccount app and
UltraAffiliates do)
calls `Client::SignIn` on a worker thread and saves the session it returns;
`SignInStart::ChooseAccount` (the default, `prompt=select_account`) or
`SignInStart::CreateAccount` (`prompt=create`) says which page of the
account the browser opens on.
The applications share one OpenID Connect client, `ultraaccount`, which the
portal registers itself (`identity/migrations/0002_recovery_keys.py`), and
one set of scopes (`kScopes`), so that one sign-in serves them all: beside
who the person is, `recovery_keys` for UltraAuthenticator, `affiliate` for
UltraAffiliates and `purchases` for the parcels UltraStore shows. A session from before a scope was asked for is refused
by that service with `insufficient_scope`; the application asks the person
to sign in once more, and the new session carries it for all.

Link `UltraAccountCore` (`Apps/UltraAccount/CMakeLists.txt`); it brings the
framework and UltraNet. `Tests/UltraAccountClientTests.cpp` runs the client
against canned answers, without a network.

## What left with the earlier service

Up to 0.1.1 the application spoke to `Server/UltraStoreAccount`, an account
service of its own under `https://store.ultraos.eu/account`. That service is
no longer run and was removed from the repository (2026-12-02) - the portal
keeps the accounts - and what only it had is not
in the window any more: the password typed into the application, the
**phone number** with its texted codes, and the **UltraAccount Plus**
subscription that paid for them. A recovery key left with the earlier
service is not in the portal: turn *Recovery* off and on again in
UltraAuthenticator (the printed recovery code keeps working meanwhile).

## What comes next

- **Paid plans** - cloud storage, ChatCube, UltraAI Cloud - and what each
  application does with them. The concept is
  [`PaidPlansConcept.md`](../Research/PaidPlansConcept.md), the guide the
  code is written from [`PaidPlans.md`](PaidPlans.md); in short:
  - The account's cloud storage, shown here: how much it may keep and what is
    paid for it. The portal sells it and tells an application so
    (`GET /v1/storage`, `Server/UltraStorePortal/README.md`, *Cloud storage*).
  - A subscription for the AI services, read the same way.
- A code by text message, once the portal has verified phone numbers.
- The devices signed in and the notices, which the account page in the
  browser has, here too.
