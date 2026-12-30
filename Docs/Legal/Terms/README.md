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
| `ChatCube.md` | Terms of service of ChatCube, English | draft 0.2, needs the bracketed items, the open points below and legal review |
| `ChatCube.de.md` | The same in German, the version meant to prevail | draft 0.2, same |
| `storage-plans.js` | For the published page: fills section 6 with the storage plans and prices the UltraStore sells at that moment | works in a browser test; the store sells no storage yet |

Both languages say the same thing, section by section; a change goes into both
in the same commit, with the version and date at the top.

## In the application

ChatCube carries both texts, in both languages: `Apps/ChatCube/cmake/ChatCubeLegalTexts.cmake`
puts the four files of this folder and of `Docs/Legal/Privacy` into the program
when it is built. They have **one version** - `**Version 0.2` in the first lines
of each - and the build stops when they differ.

- **A new ID**: the terms and the declaration to read and accept, then a page
  with the house rules, each of which is ticked. The version goes to the relay
  with the ID.
- **An ID that exists** is shown the same steps when the texts are newer than
  what its owner accepted - **from version 1.0 on**. A version 0.x is a draft:
  who makes a new ID sees it, nobody else is asked.
- **Later**: *Settings > Extras > About* opens both.

So version 1.0 is the switch: the ChatCube released with it asks everybody.
The rules on the ticked page (`Apps/ChatCube/ui/ChatCubeRules.cpp`) are section
7.2 in short; a rule is changed in both.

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

The program does what the terms promise since ChatCube 0.1.96 and relay 1.18.0:
showing and accepting them, *Report…*, deleting an ID in the application and on
the web, and the operator's tools to block an ID and close a public group.
Missing today:

| What | Why | Section |
|---|---|---|
| The legal review, the bracketed items, and then version 1.0 in all four files | From 1.0 on ChatCube asks everybody to accept them | all |
| Somebody who reads the reports, and `CHATCUBE_RELAY_REPORTS_TO` and `CHATCUBE_RELAY_SUPPORT_ADDRESS` set on the live relay | Without the first nobody is told that a report came in; the second is the address blocked people are told to write to | 8.3, 8.6 |
| The privacy link and the address of `/delete-id` on the store listings | Apple asks for the first, Google for both | — |
| A way to announce new terms six weeks ahead | ChatCube asks for new terms once a version with them is installed; it has no notice before that, and no e-mail to everybody | 11.3, 16.2 |
| In the UltraStore, for storage plans: terms for customers, a withdrawal notice, a withdrawal function (§ 356a BGB) and a cancellation button as § 312k BGB describes it, beside today's *Cancel* on the order's page | The store has terms for publishers only; section 6.5 refers to customer terms. Without the button a consumer can cancel at any time without notice | 6.5 |
| The live relay on version 1.18.0 | The texts describe 1.18.0; an older one takes no reports and deletes no ID. On 30 December 2026 `relay-chatcube.ultraos.eu/healthz` answered 1.15.0 | 4, privacy 4 |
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
7. **What stays after an ID is deleted.** The relay keeps the number of a deleted ID
   for good, so that nobody takes it over; the signed member lists of groups keep
   it too; and a group everybody has left is not deleted. Is that compatible with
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
