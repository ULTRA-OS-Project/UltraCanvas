# Server/UltraStorePortal/ultrastore_portal/web/account.py

- **0.25.2** (2027-01-02) Changing two-factor sign-in ends a removal that was asked for
- **0.25.1** (2027-01-02) Support for UltraAdminSupport: people, orders and reports under /v1/support/, refunds above a limit asked for, a lost second factor taken off by two operators and 72 hours
- **0.25.0** the account's doors (accounts/shield.py): making an account, the confirmation link again and a new password are counted in the database and cost a network that asks often a puzzle (shield_ask); signing in is counted there too, and an account that has had wrong passwords costs every further try the puzzle
- **0.24.0** and how much of it is used; leaving says that the files go too
- **0.22.0** the profile says how much cloud storage the account has
- **0.12.0** the second factor: a sign-in with the password of an account that has one goes on to its code (signin_code), also when a closed account comes back; the account's page for setting it up, turning it off and new recovery codes (two_factor_page)
- **0.11.0** a sign-up a service's request started says so in the mailed link: opened where the browser cannot go back by itself (another browser, half an hour later), it says where to sign in instead of leaving the person in the store
- **0.10.0** several accounts signed in on one browser: signing in as someone else adds an account, `choose` picks the one to go on with; signing up while signed in, and with a way back (`next`) that the mailed link follows in the browser that signed up
- **0.9.0** the recovery keys applications left with the account, on its page, each with *Remove*
- **0.8.0** closing the account, deleting it, taking a deletion back, and reactivating a closed one from the sign-in page (accounts/closure.py)
- **0.4.0** the account at an address of its own; signing in again when a service asks for it; the services a person let in
- **0.1.0**
