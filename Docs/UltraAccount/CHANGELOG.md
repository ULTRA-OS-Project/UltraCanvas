#### 2027-01-02 *0.2.5*
- **Get help.** The account's page and the sign-in page have the button: it asks the team about the account in UltraFeedback. Who cannot sign in is led to
  the help page in the browser, where an email address is enough.
- **One sign-in is enough for UltraVerify too.** Signing in on this machine asks for the permission the UltraVerify application needs. Whoever is signed in
  from before is asked to sign in once more, in UltraVerify only; every other application goes on as it is.

#### 2027-01-02 *0.2.4*
- **A lost connection, and a sign-in that the browser did not complete, are
  explained in the system's language**, no longer in the network library's
  English.

#### 2026-12-28 *0.2.3*
- **One sign-in is enough for UltraAffiliates too.** Signing in on this
  machine asks for the permission the affiliate programme's application
  needs. Whoever is signed in from before is asked to sign in once more, in
  UltraAffiliates only; every other application goes on as it is.
- **It asks for the permission to show what was bought and how far its
  parcels are**, which UltraStore needs for *Your parcels*. UltraStore asks
  whoever is signed in from before to sign in once more.

#### 2026-12-12 *0.2.2*
- **A theme of its own: System, Light or Dark.** A Theme button beside the status line, on every page, opens the choice. System follows the desktop, Light and Dark hold for UltraAccount alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-03 *0.2.1*
- **Create an account works when the browser is signed in already, and
  ends signed in here.** The button opened the account's sign-up page and
  nothing more: with an account signed in in the browser that page led to
  the store's console, and the window never heard of it. It is a browser
  sign-in now, started at the sign-up page (`prompt=create`): register,
  open the mailed link in the same browser, allow UltraAccount, and the
  window shows the new account. The window waits half an hour for it.
  Where the browser cannot come back by itself - the link opened in
  another browser or on a phone, or after the half hour - the page the
  link opens says that one step is left in UltraAccount, and the window
  says which, while it waits and afterwards: *Sign in with the browser*.
- **Sign in with the browser asks which account** (`prompt=select_account`):
  the account's *Choose an account* page lists the accounts signed in in
  the browser, with *Use another account* and *Create an account*; with
  nobody signed in there it is the sign-in page as before. The sign-in
  wait is ten minutes, where it was five.
- `UltraAccountCore` 0.3.0: `Client::SignIn` takes a `SignInStart`
  (`ChooseAccount`, `CreateAccount`) before the timeout.
- Needs the UltraStore portal 0.17.0 (`Docs/UltraStore/CHANGELOG.md`); an
  older portal answers the sign-in with `invalid_request`.
- Two new texts in all 29 languages (machine drafts, reviewed by -); three
  texts of the old *Create an account* are out of the catalogues.

#### 2026-12-02 *0.2.0*
- **UltraAccount signs in to the UltraStore portal's account.** The
  application still spoke to the earlier account service
  (`Server/UltraStoreAccount`, `https://store.ultraos.eu/account/v1/…`),
  which is no longer run (and is removed from the repository with this
  change), so *Create an account* answered HTTP 404. The
  account is the portal's now (`Server/UltraStorePortal`, an OpenID Connect
  provider); the default address is `https://account.ultraos.eu`.
  - **Sign in with the browser**: the window opens the account's own sign-in
    page, the person signs in and agrees there, and the application gets its
    tokens on a port of this machine (the authorization code flow with PKCE,
    `UltraNetOAuth2.h`). The password is never typed into the application.
    *Cancel* ends the wait; so does five minutes.
  - **Create an account** opens the account's registration page in the
    browser; **Open my account in the browser** the profile - the name, the
    password, closing the account.
  - **The session renews itself**: an access token lasts an hour and the
    refresh token gets the next one. `UltraAccount::CurrentSession()` does
    it for every application, one at a time (a lock file beside
    `session.json`), because the account takes a refresh token once.
    *Sign out* gives the tokens back to the account.
  - **Recovery keys** are kept by the portal (`<account>/v1/me/recovery-keys`),
    released for a code to the account's verified email.
  - **Gone with the earlier service**: the password pages in the window
    (sign-up, verification code, forgotten password), the **phone number**
    and the **UltraAccount Plus** subscription. A session file of 0.1 is not
    a session any more: sign in again. A recovery key left with the earlier
    service is not in the portal - turn *Recovery* off and on again in
    UltraAuthenticator.
  - `UltraAccountCore` 0.2.0: `Client::Discover`, `SignIn`, `Renewed`,
    `SignOut`, `GetProfile`, `CurrentSession`; `SignUp`, `VerifySignUp`,
    the password `SignIn`, `GetMe`, the phone and subscription calls are
    removed. An address the account names is opened only when it is `https`
    (or `http` on this machine) and free of characters a shell would read.
  - `Tests/UltraAccountClientTests.cpp`: the client against canned answers.
  - The 21 new texts in all 29 languages (machine drafts, reviewed by -);
    the texts of the removed pages are out of the catalogues.

#### 2026-11-26 *0.1.1*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-22 *0.1.0*
- **UltraAccount: the one ULTRA OS account, in its own window.** Create an
  account (the address verified with a mailed code), sign in (with the
  authenticator code when two-factor sign-in is on), reset a forgotten
  password, and sign out. Signing in here signs in every application on the
  machine: the session is kept in UltraAccount's data folder, readable by the
  owner only, and the applications that rest on the account read it from
  there.
  - **Phone number**, verified by a texted code. A text message costs money
    to send, so a number needs **UltraAccount Plus**, the paid plan.
  - **Subscription**: the plan the account is on and until when; a licence
    for UltraAccount Plus from the store or the payment page is pasted and
    activated here.
  - **Recovery keys**: the applications that can be recovered with a code to
    the account's email or phone - UltraAuthenticator's forgotten master
    password, first - listed, and removed one by one.
  - `core/UltraAccountClient.h` is the client every application shares
    (`UltraAccountCore`).
