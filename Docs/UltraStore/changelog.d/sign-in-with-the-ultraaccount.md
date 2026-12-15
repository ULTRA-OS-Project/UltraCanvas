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
