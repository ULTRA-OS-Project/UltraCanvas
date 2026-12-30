# Terms of service

The terms ULTRA OS Development GmbH publishes at www.ultraos.eu for the services
it runs, kept here next to the code they describe. A product gets terms when
people use a service of the company through it: ChatCube does, because of its
relay. A desktop application that talks to no company server needs none; its
licence is enough.

What happens to people's data is in the [privacy declarations](../Privacy/README.md).

## Files

| File | What it is | Status |
|---|---|---|
| `ChatCube.md` | Terms of service of ChatCube, English | draft 0.1, needs the bracketed items, the program parts below and legal review |
| `ChatCube.de.md` | The same in German, the version meant to prevail | draft 0.1, same |
| `storage-plans.js` | For the published page: fills section 6 with the storage plans and prices the UltraStore sells at that moment | works in a browser test; the store sells no storage yet |

Both languages say the same thing, section by section; a change goes into both
in the same commit, with the version and date at the top.

## Storage plans and prices

The free amount, the plans, their names and their prices are the operator's to
change in the store (`/operator/storage/` or UltraCloud Admin) and need no new
version of the program. So the terms name **no price**:

- Section 6.4 points to <https://store.ultraos.eu/storage/>, which is always
  current, and says that what the store shows when ordering counts.
- On the published page, `storage-plans.js` puts the current table under it, from
  `GET https://store.ultraos.eu/v1/storage/plans`:

  ```html
  <div id="storage-plans" data-lang="en"></div>  <!-- or "de" -->
  <script src="storage-plans.js"></script>
  ```

  The `div` is already in both texts. Does the store not answer, or sell nothing
  yet, the place stays empty and the link above it remains.

Three amounts are written out, each with "currently": **5 GB** free, **64 MB** per
file without a plan, **2 GB** per file with one. Whoever changes one of the first
or the last in the store changes sections 6.2 and 6.3 too.

On 30 December 2026 the store answered `connected: false` with no plans, and the
storage page did not exist (404). Section 6 can be published only once the
storage is connected (*Cloud storage* in `Server/UltraStorePortal/README.md`).

## Before the terms can take effect

Terms bind nobody who was not shown them, and they promise things the program
must be able to do. Missing today:

| What | Why | Section |
|---|---|---|
| The terms and the privacy declaration, shown and agreed to at *Create my ChatCube ID*, with the version agreed to kept | Without it no contract is made on these terms; Google Play asks for it before people post anything | 2.1 |
| Both texts linked in the settings (*Extras > About*) and on the store listings | Apple and Google ask for the privacy link in the application | — |
| Deleting a ChatCube ID in the application, and by a link on the web; a call for it at the relay | Apple and Google ask for it where an application lets people create an account. The relay has no way to delete an ID at all, so an operator would have to do it in the database by hand | 12.2, privacy 7.2 |
| *Report* for ChatCube's own chats, requests and public groups | Both app stores ask for reporting inside the application. Today only Telegram's chats have it; the terms offer e-mail | 8.3 |
| Tools for the operator to block an ID and close a public group | The terms promise these measures; the relay has neither | 8.5 |
| A way to tell everybody about new terms | Six weeks' notice, by e-mail or in the application | 11.3, 16.2 |
| In the UltraStore, for storage plans: terms for customers, a withdrawal notice, a withdrawal function (§ 356a BGB) and a cancellation button as § 312k BGB describes it, beside today's *Cancel* on the order's page | The store has terms for publishers only; section 6.5 refers to customer terms. Without the button a consumer can cancel at any time without notice | 6.5 |
| The live relay on version 1.17.0 | The texts describe 1.17.0. On 30 December 2026 `relay-chatcube.ultraos.eu/healthz` answered 1.15.0 | 4, privacy 4 |
| Mailboxes that are read: privacy@, support@, abuse@, security@, dsa@ | They are named in the texts, in brackets | 8, 12, 18 |

## Questions for the lawyer

Compared with the text at gesetze-im-internet.de on 30 December 2026: §§ 2, 3, 9 and
29 TDDDG, §§ 312, 312k, 327r and 356a BGB, § 36 VSBG. Every other provision named
here or in the texts, the Digital Services Act and the GDPR included, was cited
without reading its current wording.

1. **Right of withdrawal.** The contract costs no money but people give data.
   § 312(1a) BGB exempts it when the data is used only to provide the service or
   to follow the law; then there would be no right of withdrawal, and the rules
   for digital products might not apply either (§ 327(3) BGB). Is that so here, with the logs and
   the counters against misuse? Storage plans cost money, so there it applies.
2. **Digital Services Act.** Messengers are largely outside it, but public groups
   of up to 256 people that anybody signed in can find and join may count as
   making content public. Is the relay a hosting service or an online platform
   for them? Does the exemption for small companies (Art. 19) apply? Sections 8.3
   to 8.8 are written so that they fit the stricter reading.
3. **Telecommunications law.** Is ChatCube a number-independent interpersonal
   communications service, and does that bring a duty to notify the
   Bundesnetzagentur, a security concept and information duties under the TKG?
   § 9(1) TDDDG wants traffic data deleted as soon as the connection has ended
   unless it is still needed. Is there a basis for the logs privacy 4.5 describes,
   which name looked-up IDs, and for how long?
4. **Supervisory authority.** § 29(1) TDDDG names the BfDI for telecommunications
   services. Is LDI NRW right for the rest, as privacy 7.3 says?
5. **Age.** Is [16] right? Art. 8 GDPR counts only where the basis is consent,
   and minors need their guardians for the contract. No age is checked.
6. **Phone number.** The application insists on one, but recovery works by e-mail
   alone. Is it necessary (Art. 5(1)(c) GDPR), or should it become optional?
7. **What stays after an ID is deleted.** The signed member lists of groups keep
   the ID's number, and empty groups are never deleted. Is that compatible with
   Art. 17 GDPR, and which period should apply? The same for IDs nobody uses.
8. **IP addresses between contacts, and maps.** Is the notice in privacy 4.4
   enough? May OpenStreetMap be contacted for a received place without asking?
9. **Measures and notice periods.** Sections 8.5, 12.3, 12.6 and 16.3: are the
   periods fair to consumers, and is ending the contract after a refused change
   allowed?
10. **Arbitration.** The statement under § 36 VSBG (17.3); a company with ten or
    fewer staff at the end of the year before need not make it. The EU's own platform
    for online disputes was closed in July 2025, so no link to it is given.
11. **App stores.** Section 15.2 carries what Apple asks of a licence of one's
    own; compare it with Apple's current text. Does its transfer limit go together
    with the MIT License? Telegram's terms for its API should be read in full
    before section 9.2 is final.
12. **Processors and countries.** Hosting, e-mail, SMS and the storage behind the
    ULTRA OS Cloud: names, contracts (Art. 28 GDPR) and safeguards.

## Keeping them true

A pull request that changes a limit, what the relay stores, a server ChatCube
contacts, or what is free, changes these texts and the privacy declaration in the
same change. The limits in section 4.3 come from `Server/ChatCubeRelay`
(`chatcube_relay/config.py`).

## Publishing

As described in [Privacy/README.md](../Privacy/README.md#publishing): the website
shows the current text, the repository keeps the history. Keep earlier versions
readable on the website too; section 2.3 promises it. Fill every `[…]` first.
