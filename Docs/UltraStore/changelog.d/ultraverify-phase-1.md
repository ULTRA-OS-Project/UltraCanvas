- **UltraVerify, its first phase: who is behind a publisher is checked** (`Server/UltraStorePortal` 0.35.0, its README's *UltraVerify*). A company, a sole
  trader, an association, a school, a university or a public authority is confirmed when three questions are answered: does it exist, is it really them, may
  this person act for it. **Off until `ULTRASTORE_PORTAL_VERIFY=1`**; until then nothing of the store is different. After the update: `migrate`.
  - The operator's staff look up the official entry, print a letter with a code to the address *in that entry*, and meet the person in a video call. A VAT id
    is looked up at the EU's VIES and a website is proven by a file on it. A university and an authority need two operators; a refusal has a reason and is
    answered once.
  - A new operator role, `verifier`, decides and is the only one that opens what is sealed: names, birthdays, papers and the notes about people. It needs
    two-factor sign-in, and an admin does not have it. No number and no picture of an identity document is kept.
  - A confirmed organisation has a public page and a mark, on its publisher's pages and in the shops, and an answer at `GET /v1/verify/organisations/<id>`.
  - With it on, a new publisher is approved once it is verified. Those there before have six months; after that their new apps and products wait, and what is
    on sale stays on sale.
- **The shops' *Verified* badge meant only that something was typed into the VAT id field.** With UltraVerify on, the mark of a real check takes its place.
