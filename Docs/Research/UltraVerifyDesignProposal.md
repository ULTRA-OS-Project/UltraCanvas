# UltraVerify — verifying people and organisations across ULTRA OS (Investigation and Proposal)

**Date:** 2026-12-29
**Status:** Phases 1 (2026-12-31, portal 0.35.0) and 2 (2027-01-01, portal
0.36.0 and the [application](../UltraVerify/README.md) 0.1.0) are built and
switched off until the lawyer's answers of §7 are there; phases 3 to 5 are
proposed. The owner accepted every recommended answer of §9. How it works
and is set up: the portal's
[README, *UltraVerify*](../../Server/UltraStorePortal/README.md#ultraverify).
Where it differs from this text: §12 and §13.
**Scope:** one service and one application that check who somebody is - an
adult, a child, a pupil, a student, a company, an association, a school, a
university, a public authority - and tell the other ULTRA OS services the
answer they need, and no more than that.

This document follows the shape of the other investigations in this
directory ([`UltraAffiliatesDesignProposal.md`](UltraAffiliatesDesignProposal.md),
[`UltraAdsDesignProposal.md`](UltraAdsDesignProposal.md)). What it says about
the repository was read in the tree on this date. What it says about the
outside world has one of two marks:

- **[search]** - taken from summaries of a web search on 2026-12-29. The
  pages themselves could not be opened from this environment.
- **[unverified]** - the author's knowledge, not checked at all.

§7 is a list of questions, not legal advice.

**Name.** *UltraVerify*, as asked. It follows UltraAccount, UltraAds and
UltraAffiliates: a service the others share.

---

## 1. Recommendation

**Build UltraVerify as a module of the store portal with an address of its
own (`verify.ultraos.eu`), and an application, `Apps/UltraVerify`, in which a
person shows and checks proofs. Verify organisations first, because verified
schools, universities and companies can then vouch for their own people. Keep
the result of a check and never the document. Never ask a child for a
document: a parent or a school vouches for them.**

| Decision | Reason |
|---|---|
| One service for every kind of check (§5.1) | Three places check people or organisations today, each in its own way and none knowing of the others (§3). A person checked for one service should not be checked again for the next. |
| A module of the portal, not another server (§6.1) | The portal has the accounts, the sign-in for other services, the operator's roles, the audit log, mail, text messages and the erasure of accounts. UltraVerify needs all of them. The portal has already replaced three separate servers (accounts, marketplace, payment). |
| Its own key, its own role, no foreign keys into other modules (§5.8, §6.1) | What it keeps is more sensitive than anything else in the portal. This way it can move to a server of its own later without being rewritten. |
| Organisations first (§8) | It is where the need is greatest and the personal data least. No pupil can be confirmed before a school is. |
| Three questions for every organisation: does it exist, is it really them, may this person act for it (§5.3) | Most fraud with company profiles gets the first one right - the company exists - and fails the second or the third. |
| Call back through the register, never through the application (§5.3) | A code goes to the address in the official record. An address the applicant typed proves only that they can read their own mail. |
| Organisations vouch for their people (§5.4) | A university knows who its students are, and a school its pupils. UltraVerify does not need to know their names. |
| A child is vouched for, never examined (§5.5) | A child needs no document, no photo and no public mark. |
| Services get an answer, not the data (§5.6) | "18 or older: yes" instead of a date of birth. |
| Every confirmation ends (§5.7) | Students graduate, directors change, documents expire. |
| Prepare for the EU's digital identity wallet, do not wait for it (§5.2) | It will be the best proof of identity and age there is. On 2026-12-24, the day it was due, no member state had a certified one **[search]**. |

**Do not** build face recognition, keep copies of documents, give a child a
public badge, let software refuse anybody by itself, or sell checks to
outside companies before §7's question L6 is answered.

---

## 2. The request, made precise

| Asked | Read as |
|---|---|
| "Common users" | Adults with an ULTRA account. Most of them never need UltraVerify: nothing asks for a check until something needs one (§5.1). |
| "Children" | Anyone under 18. Below the age at which a country lets a child agree to an online service alone - 16 in Germany, 13 to 16 across the EU **[search]** - a parent has to agree for them. |
| "Students and pupils" | A *pupil* belongs to a school, a *student* to a university. Both are confirmed by the institution (§5.4). A pupil is usually also a child. |
| "Companies" | Registered companies, and sole traders and freelancers, who are in no company register. |
| "Organisations" | Associations, foundations, charities, clubs, churches, parties. |
| "Schools", "universities" | Schools of every type, and state-recognised universities. |
| "Administration" | **Public authorities**: a town, a ministry, an agency. It could also mean the people who administer ULTRA OS; those are the portal's operators and have roles already (`accounts/roles.py`). Decision V8 asks. |

### 2.1 Worked examples

| # | What happens | What the service learns |
|---|---|---|
| 1 | Anna, 34, installs a free app | Nothing is asked. UltraVerify is not involved. |
| 2 | Anna buys a game rated 18. The store asks once; she shows her passport in a video call | *18 or older: yes.* Not her name, not her birthday. |
| 3 | Anna buys a second one a year later | The same answer, without a second check |
| 4 | Anna applies as an affiliate. The programme needs a name and an age | Her name and *18 or older*, after she agrees to share them. No new check: example 2's still holds |
| 5 | Nordfertigung GmbH applies as a merchant. A letter with a code goes to the address in the commercial register; its managing director enters it | A confirmed company, its register entry, and that this person may act for it |
| 6 | Somebody applies as *Nordfertigung GmbH* with an address of their own | The letter goes to the real company. The application waits, then lapses |
| 7 | A school is confirmed. A teacher prints 28 codes for class 7b; each pupil enters one | *Pupil at a confirmed school.* UltraVerify never learns the pupils' names |
| 8 | Ben, 21, signs in at his university | *Student*, until the end of the academic year |
| 9 | Ben graduates | His proof ends on its date. Services that gave him the student offer see that it ended |
| 10 | Mia, 11, wants an account. Her father, who is identified, sets it up | *A guardian has agreed.* Mia shows nothing |
| 11 | Mia tries to buy a game rated 16 | The request goes to her father |
| 12 | Mia turns 16 in Germany | From then on she agrees to online services herself. Both are told |
| 13 | Mia turns 18 | The link to her father ends. Both are told |
| 14 | Ben shows a QR code at a museum's till; the till scans it with UltraVerify | *Student, valid today, "Ben K."* The museum needs no account |
| 15 | An operator refuses an association because its register entry was struck off | The association reads the reason and can answer it |

---

## 3. What exists today

| Piece | What is there | Where |
|---|---|---|
| The account | An email, a name and a password; the email is proven by a mailed link. **No phone number, no date or year of birth, no country, and no account without an email address** | `Server/UltraStorePortal`, `accounts/models.py` |
| A person's identity check | **Built, for affiliates only.** The operator looks at a document and writes down the name, the date of birth, the kind of document, its country and its expiry. No picture is kept. One person has one profile; an affiliate is 18 or older | `affiliates/models.py` (`id_*`), `affiliates/services.py` (`activate`, `same_person`) |
| A proven phone number | Built, again for affiliates only: a six-digit code by text message. ChatCube's relay has a second one for its own accounts, which are not ULTRA accounts | `affiliates/texts.py`; `Server/ChatCubeRelay` |
| Merchants and publishers | An operator approves or rejects with a message. The model has a legal name and a VAT id, but **no register number, no country and no record of what was checked** | `store/models.py` (`Publisher`), `store/services.py` (`decide_publisher`) |
| Schools and universities | They apply to the Ultra AI Pool with a name, a kind and a contact; its administrator approves. **What proved that the school is one is not recorded** | `Server/UltraAIPool` (`institutions`) |
| Age ratings | Every app and product can carry one (PEGI 3 to 18). **It is shown and nothing acts on it**: nobody is asked their age | `store/models.py` (`age_rating`), the templates |
| Sign-in for other services | The portal is an OpenID Connect provider with scopes and a consent page. A service that is not ours sees a person under an id made for it alone | `identity/` |
| Sealing a secret in the database | AES-256-GCM under a key that is in no database, for the recovery keys | `identity/recovery.py` |
| Leaving | An account is closed, reactivated or erased, and the modules follow | `accounts/closure.py` |
| Reading a QR code with the camera, making one | Built | `Plugins/QRCode`, UltraAuthenticator's *Scan* |
| A child, a parent, a class, a school's staff | **Nothing** in any application or service | - |

**Four promises already made that nothing keeps yet.** UltraVerify is what
they are waiting for:

1. The design of the merchant sign-up says *"The operator checks these
   against the company register and the VAT information exchange system
   before the shop opens"* (`Docs/UltraStore/design/MerchantSignUp.dc.html`).
2. The design of the account sign-up asks for the year of birth, *"for
   age-rated games and videos"* (`AccountSignUp.dc.html`).
3. The advertising proposal has rules for *"an account of a minor"*, for when
   *"the service knows the year of birth"* (its §4.5). It never does.
4. The education video says ULTRA OS is *"completely free for schools,
   colleges and universities"* (`Docs/VideoScripts/`). Somebody has to be
   able to tell what a school is.

---

## 4. How others do it

| Who | How | What we take from it |
|---|---|---|
| Google's Android developer verification | An organisation needs a D-U-N-S number, which takes up to 28 days; a person shows an identity document. Students and hobbyists who do not want to can have a limited account without one, for up to 50 devices (read on Google's page, 2026-12-29) | A way in without a document for people who need little. Not the D-U-N-S number: it proves that a company is listed, not that the applicant is that company. |
| Bluesky | Two things side by side: a domain name as the user name proves itself, and chosen organisations ("trusted verifiers") confirm their own people. Tapping the mark shows who confirmed it **[search]** | Organisations vouch for their people, and a mark always says who stands behind it. |
| University logins (eduGAIN) | The university tells a service *student*, *staff* or *member* without having to give a name. National networks such as Germany's DFN-AAI connect services **[search]** | The best proof that somebody is a student, and it needs no document. |
| Germany's school login VIDIS | A service gets a pseudonym and a role - teacher, pupil or head - through OpenID Connect, and a first name for teachers only **[search]** | Exactly the data a school service needs. The portal knows the protocol from the other side. |
| The EU's age verification app | Proves "over 18" and nothing else. Seven countries are piloting it **[search]** | Age without identity. |
| The EU's digital identity wallet | A state-issued identity on the phone that shows single facts. Germany's is announced for 2027 - by one source for 2 January; its reference document lists age thresholds of 12, 14, 16, 18, 21 and 65 **[search]** | The strongest proof. §5.2 plans it as one method among several. |
| The European business wallet | The same for companies. Council and Parliament agreed provisionally on 2026-12-11; it is not law yet **[search]** | Nothing to build on now. A method to add once it exists. |

---

## 5. The design

### 5.1 One idea: a proof

Everything UltraVerify produces is a **proof**: one statement, about one
person or organisation, with who says so, how it was established and until
when it holds.

| Proof | About | Says | Who establishes it |
|---|---|---|---|
| `phone` | person | this number reaches them | a texted code |
| `identity` | person | this is their name | an identity check (§5.2) |
| `age` | person | they are at least 13, 14, 15, 16 or 18 | an identity check, or their guardian |
| `guardian` | adult and child | this adult looks after this child | the adult, who is identified (§5.5) |
| `member` | person and organisation | pupil, student, teacher, staff or representative there | the organisation (§5.4) |
| `domain` | organisation | this internet domain is theirs | a file on the website |
| `registered` | organisation | it is in this register under this number | an operator, with the entry |
| `vat` | organisation | this VAT id is valid and belongs to this name | the EU's VIES service |
| `address` | organisation | post to the registered address reaches them | a code in a letter |
| `confirmed` | organisation | all three questions of §5.3 are answered | an operator |

**Nothing asks before something needs it.** There is no "verify your
account" campaign. A service asks for the one proof it needs at the moment it
needs it, and says why.

**A machine gathers, a person decides.** A code, a signature or a file on a
website proves itself. Everything that takes judgement - a document, a
register entry, an authority to act - is decided by an operator. Software may
collect the evidence and point out what does not fit. It never refuses
anybody.

**Every refusal gives its reason and can be answered.** The person may reply
once on the record, and a second operator decides.

### 5.2 Checking a person's identity

Three strengths, in words that say what happened. A service names the least
it accepts:

| Strength | What happened | Good for |
|---|---|---|
| **seen** | An operator looked at a picture of a document | a first check, low risk |
| **met** | An operator saw the person and the document together, in a video call | being paid, acting for a company, being a guardian |
| **proven** | The state's own electronic proof: a wallet or the electronic identity card | everything |

The words deliberately avoid *low*, *substantial* and *high*, which have a
legal meaning in EU law.

| Method | Gives | When |
|---|---|---|
| A picture of the document, looked at by an operator | seen | Phase 2. A picture proves little by itself: whoever has somebody's document can photograph it. |
| A video call with an operator | met | Phase 1 for whoever acts for an organisation, phase 2 for everybody. The normal way until wallets are common |
| The EU digital identity wallet | proven | Phase 5, once Germany's is out. We have to register as a service that asks **[search]** |
| The EU age verification app | proven, for `age` alone | Phase 5. The person stays anonymous |
| A commercial identity service | met or better | Only when there are more checks than the staff can do (decision V2). It costs a fee per check and sees every person's document |

Each method is one module behind one interface, as the payment providers are
(`billing/providers/`): another one is one more file and its settings.

**The picture of a document.** The application prepares it on the person's
own device, before anything is sent: it writes *Copy for UltraVerify* and the
date across it, and covers the document's number and whatever else is not
needed. German law allows a copy only with the holder's consent and only when
it is recognisable as a copy for good **[search]**. It is stored encrypted,
opened by the operator who decides, and **deleted with the decision**, after
14 days at the latest.

**One person, one identity.** Today the portal compares names and birthdays
in clear text to find a person's second profile. UltraVerify keeps a keyed
hash of name, birthday and country instead. Two accounts with the same hash
are shown to the operator, not refused: twins and common names exist.

### 5.3 Checking an organisation

Every kind of organisation answers the same three questions. Only the sources
differ:

| Kind | Does it exist? | Is it really them? | May this person act for it? |
|---|---|---|---|
| **Company in a register** | The register entry; the VAT id through VIES | A code by letter to the registered address | Named in the register as managing director, or a written authority from somebody who is |
| **Sole trader, freelancer** | VAT id or trade licence | A code by letter to the business address | It is the person: their own identity check, *met* |
| **Association, foundation, charity, church** | The register of associations or foundations, or the authority that recognises it | A code by letter to its registered seat | A board member named in the register, or a written authority |
| **School** | The school directory of its state or country, with the school's number | A code by letter to the address in the directory | The head, or a written authority on the school's paper |
| **University** | The state's list of recognised universities; the free registry ROR | A code by letter to the address of its administration | A written authority of the administration |
| **Public authority** | The state's own directory | A code by letter to the address in the directory | A written authority of its head |

Rules that hold for all of them:

- **The address comes from the record.** If the applicant says the record is
  out of date, the record is corrected first.
- **An address at a university's or school's domain proves a member, never
  the administration.** A student can have one too.
- **The person who acts is identified** (*met* or *proven*). An organisation
  can add more people after that; its first one appoints them.
- **Universities and public authorities need two operators**, because their
  mark is worth the most to a fraudster.
- **What was checked is written down**: the register, the number, the date,
  who looked, and what the entry said.

**What can be looked up, and how:**

| Source | State |
|---|---|
| VIES, EU VAT ids | A free service with an interface for programs. Giving our own VAT id returns a reference number as evidence, at least through its older interface **[search]** |
| German company register | Free to read since August 2022. **No interface for programs; its terms limit it to 60 lookups an hour and forbid copying it systematically [search].** So an operator looks, and the portal offers the link and a form for the entry |
| GLEIF, the global index of company identifiers | Free, no registration **[search]**. Useful for large companies; most small ones are not in it |
| ROR, research organisations | Free, public domain, with the web domains of some entries **[search]** |
| German schools | **There is no list for the whole country**; each state keeps its own, some charge for it, and North Rhine-Westphalia's is open data **[search]** |

### 5.4 An organisation vouches for its people

Once an organisation is confirmed, it may say who belongs to it. Four ways,
from the simplest:

| Way | For | How |
|---|---|---|
| **Codes on paper** | schools, clubs | The school makes a sheet of codes for a group ("7b") and prints it. Each pupil enters one. The names stay on the school's paper |
| **An address at its domain** | companies, universities | A mailed code to `...@tu-example.de` proves a member. It does not say *student*, because staff and often former students have one too |
| **The university's own login** | students | The person signs in at the university, which answers *student*. Through DFN-AAI and eduGAIN |
| **The school's own login** | pupils and teachers in Germany | VIDIS: a pseudonym and a role |

The Ultra AI Pool's access keys work like the first way, and its form of code
is kept: no letters that look alike.

**A school gives no names.** UltraVerify knows the account, the school, the
role and the label the school chose. That is enough for every service in
§5.10, and a lost database would not be a list of children.

**A membership ends** on the day the organisation chose, by default at the
end of the school year or academic year, and never later than 12 months. The
organisation renews a whole group at once, and takes back a single code or
person at any time.

### 5.5 Children and their guardians

**The rules**

1. A child is never asked for a document, a photo or a video call.
2. A child has no public mark, and no service shows that an account is a
   child's.
3. A child can only be found by the people who look after them.
4. What is known about a child is the month and year of birth. That is enough
   to work out the age; a birthday counts from the first of the next month.

**How it goes.** An adult who is identified (*met* or *proven*) opens
*Family* in the application, enters what to call the child and the month and
year of birth, declares that they are a parent or guardian, and gets a code
for the child's device. A child who has an account already sends the request
the other way: a QR code the parent scans.

**What this proves, honestly.** It proves that an identified adult has said
so. It does not prove that they are the parent; no online service can know
that without papers from a registry office. The law asks for *reasonable
efforts* that fit the risk **[search]**. An identified adult who signs a
declaration is more than most services ask for. Asking every family for a
birth certificate would collect far more than it protects (decision V4).

**A second guardian** is added by the first. Either may agree to something,
and both see what was agreed.

**What a guardian decides**: whether the child may use a service, buy
something, or use something rated above their age. UltraVerify carries the
question and the answer. The service that asked enforces it.

**When it ends.**

| When | What happens |
|---|---|
| The child reaches the age at which their country lets them agree alone (Germany 16) | They agree to online services themselves from then on. The guardian keeps the age rating and purchases until 18, unless they let go earlier |
| The child turns 18 | The link ends by itself |
| Two guardians disagree about the link itself | An operator freezes it as it is. UltraVerify does not decide who has custody (§7, L9) |

**What has to change in the account first:** the portal's account needs an
email address, which a small child does not have. A child's account gets a
sign-in name instead, and its mail goes to the guardian.

### 5.6 What a service gets

A service asks through the account's sign-in, with new scopes. The person
sees on the consent page what is shared, and may refuse:

| Scope | The answer |
|---|---|
| `age_16`, `age_18` | *yes* - or nothing |
| `verified_name` | the name from the identity check, its strength and date |
| `education` | the role (pupil, student, teacher) and the kind of institution |
| `education_institution` | which institution |
| `organisations` | the confirmed organisations this person may act for |
| `guardian_consent` | that a guardian has agreed to this service |

- **A "no" is never sent.** A service that asks for `age_18` learns *yes* or
  that no such proof was shown. Otherwise the question itself would find the
  children.
- **`guardian_consent` does tell a service that it deals with a child.** So it
  is sent only to a service the guardian has agreed to.
- **An outside service sees an id made for it alone**, as with every sign-in
  today, so two services cannot compare whom they know.
- **The person sees who was told what and when**, and takes it back. The
  service is refused from then on.
- **A missing proof is not a dead end.** The service sends the person to
  UltraVerify, which leads them through the check and back.

The answers use the format of *OpenID Connect for Identity Assurance*, which
was made for this and is final since 2024 **[search]**, so that an outside
service can use an ordinary library:

```json
{
  "sub": "f3c1...",
  "verified_claims": {
    "verification": {
      "trust_framework": "ultraverify",
      "assurance_level": "met",
      "time": "2027-03-14T10:22:00Z"
    },
    "claims": { "age_over_18": true }
  }
}
```

### 5.7 How long a proof holds

| Proof | Holds for | Then |
|---|---|---|
| `identity`, `age` | the age stays true for good; the name until the document expires, 10 years at most | a new check when something asks |
| `phone` | until the number is changed | a new code |
| `member` | the date the organisation chose, 12 months at most | the organisation renews |
| `guardian` | until 18 | ends |
| `vat` | 6 months | looked up again by the portal |
| `domain` | 6 months | read again by the portal |
| `confirmed` | 24 months | an operator looks at the register entry again; a new letter only if the address changed |

A proof can be withdrawn at any time: by the person, by the organisation that
gave it, or by an operator with a reason. Services that got it are told.

### 5.8 What is kept, and who can read it

| What | Kept? | How | Until |
|---|---|---|---|
| Picture of a document | only while it is decided | encrypted, one key per picture | the decision, 14 days at most |
| Number of the document | never | - | - |
| Name and birthday from the check | yes | sealed with UltraVerify's own key | the person withdraws the proof, or the account is erased |
| Kind of document, country, expiry, date, operator | yes | plain | the same |
| A child's month and year of birth | yes | sealed | 18, or the account is erased |
| Pupils' and students' names | never | - | - |
| Letters of authority | the text of the decision; the paper only while it is decided | encrypted | the decision |
| An organisation's register entry | yes | plain, public anyway | the organisation leaves, plus what the law asks (§7, L10) |
| Who was told what | yes | plain | 24 months |

- **The key is in no database and no backup of one**, as for the recovery
  keys.
- **A new operator role, `verifier`**, may decide and is the only one that
  can open a sealed field or a picture. An `admin` cannot by being an admin.
  Each opening is a row in the audit log.
- **A verifier must have two-factor sign-in.** The portal has the second
  factor; the rule that demands it is on its list of what comes next (step 8)
  and has to be built for this.
- **The logs hold ids, never names.**

### 5.9 What the public sees

| | Public mark |
|---|---|
| Confirmed organisation | **Always.** A page at `verify.ultraos.eu/o/<id>`: the name, the kind, the register and number, the domain, since when, checked until when |
| Adult | **Only if they want.** *Identity checked* beside their name - and only beside the name that was checked: changing the display name removes the mark |
| Child | **Never** |
| Pupil, student, teacher | Never by itself; they show it when they choose |

**A mark says what was checked and nothing more.** *Confirmed company*, not
*trustworthy*. Clicking it opens the page that lists what was checked. Its
absence means nothing, and no page treats it as a warning.

### 5.10 Who uses it

| Service | Today | With UltraVerify |
|---|---|---|
| UltraStore: publishers, merchants, suppliers | An operator looks, nothing recorded | A confirmed organisation, or an identified person who sells alone. The mark on the seller's page |
| UltraStore: age-rated apps, games, videos | The rating is shown | From 16 up, the shop asks for `age_16` or `age_18`; a child's request goes to the guardian |
| UltraStore: the offer for schools and universities | Announced, not built | `education`, or a confirmed school |
| UltraAffiliates | Its own ID check and phone code | Asks for `verified_name`, `age_18` and `phone`. Its columns move (§6.3) |
| UltraAds, direct ads | The operator confirms each advertisement | *Who paid for this* names a confirmed organisation |
| Ultra AI Pool | Its administrator approves | The school applies with its UltraVerify id |
| ChatCube | No link to the ULTRA account | A confirmed organisation can connect its ChatCube account and be recognised. Later: a guardian agrees to a child's new contacts |
| UltraMail | A built-in list of known brands' domains against forged senders | Confirmed organisations' domains join the list |

### 5.11 The application, `Apps/UltraVerify`

One program for phones and computers, on the framework's elements, signed in
through `UltraAccountCore` like UltraAffiliates. It has five pages; one that
does not concern a person is not shown:

| Page | What it does |
|---|---|
| **My proofs** | What is confirmed, by whom, until when; what is running; who was told; *Show* |
| **Check** | Scans somebody else's QR code and says what it proves. **Works without an account and without a network** |
| **Family** | The children, what they are asking for, what was agreed; a second guardian |
| **Organisation** | The state of the application, the code from the letter, the people who may act, groups and code sheets to print, renewals |
| **Get verified** | Leads through one check: which proof, which way, the document prepared on the device, the appointment |

**Showing a proof.** *Show* makes a QR code with one statement, the first
name and an initial, and the time. It is signed by UltraVerify and holds for
five minutes, so a photographed code is soon worthless. **What it cannot do:**
stop somebody from handing a friend their unlocked phone. The first name on
the code is there for the person at the till to ask. It does not replace a
student card where a photo is demanded.

The signature is Ed25519, which both sides have already: UltraCrypt in the
application, `cryptography` in the portal. It is the same way the store's
catalogue and licences are signed.

**The web does all of it too**, except scanning, at `verify.ultraos.eu`: a
school's office will not install a program to enter a code.

### 5.12 Abuse

| Risk | Defence |
|---|---|
| Pretending to be a real company | The letter goes to the registered address (§5.3) |
| Pretending to be a school to get at its pupils or the free offer | The same, plus the school's number in the official directory |
| A look-alike name, *Nordfertigunq GmbH* | The mark names the register and number; names close to a confirmed one are shown to the operator |
| A stolen document | *seen* is not enough for being paid, acting for others or being a guardian |
| A faked face in a video call | The operator asks for movements with the document in hand. This will get harder to see; it is one more reason to take the wallet as soon as it can be used |
| A stranger declares themselves a child's guardian | They must be identified, so they are known by name; the child's side has to accept; the child's account shows who its guardians are; anyone can report it, and a report freezes the link |
| Somebody sells their student proof | One proof belongs to one account; a university login or a code is good for one account |
| A teacher hands out codes to friends | Codes are counted against the size of the group; the school sees which were used and takes them back |
| An operator looks up a celebrity | Every opening is logged and needs an open case; a second person reads the log monthly |
| The database is stolen | No documents, no pupils' names, names and birthdays sealed under a key that is not in it |
| Somebody tries emails to learn who is verified | No page answers that. A mark appears only where its owner put it |

---

## 6. Where it lives

### 6.1 A module of the portal

| | A - a module, `ultrastore_portal/verify/` | B - a server of its own |
|---|---|---|
| Accounts, sign-in, consent page | there | asked for over the network |
| Operators, roles, two factors, audit log | there | built again |
| Mail, text messages, erasing an account | there | built again, or called |
| One thing to run and back up | yes | two |
| A break-in at the shop reaches the proofs | the sealed fields only with the key, which the same server has to have | less likely |

**Recommended: A**, built so that it can become B:

- its tables name an account by its id, without a foreign key;
- they may live in a database of their own, by a setting;
- the other modules call `verify/services.py` and never read its tables;
- it has its own address from the first day, so moving it changes no link.

The last row of the table is the one real argument for B. It becomes decisive
when outside companies ask UltraVerify for checks (decision V10), and not
before. What reduces it in A is that little is kept (§5.8).

The portal answers two hosts today, the store's and the account's
(`identity/hosts.py`); UltraVerify is the third.

### 6.2 What it is made of

| Part | What |
|---|---|
| `verify/models.py` | `Organisation`, `Representative`, `Proof`, `Case` (one check, with its state), `Evidence` (encrypted, short-lived), `Group` and `Code`, `Guardianship`, `Disclosure` (who was told) |
| `verify/services.py` | open a case, decide it, withdraw, renew, answer a scope |
| `verify/methods/` | one module per method behind one interface: `letter`, `domain`, `vies`, `document`, `call`, `codes`; later `wallet`, `edugain`, `vidis` |
| `verify/seal.py` | the sealed fields, as `identity/recovery.py` does it, with a key of its own |
| `web/verify.py`, `web/operator_verify.py` | the pages; the operator's queue with its two-person rule |
| `api/verify.py` | the calls the application makes |
| `waiting.py` | one more kind of thing that waits for an operator |
| `Apps/UltraVerify/core` | `UltraVerifyCore`: the client, and the check of a signed QR code |
| `Apps/UltraVerify/ui` | the five pages |

A case is `open` → `waiting for the applicant` or `waiting for an operator` →
`confirmed`, `refused` or `lapsed` (90 days without an answer).

| Call | For |
|---|---|
| `GET /v1/verify/me` | my proofs, my cases, who was told |
| `POST /v1/verify/cases`, `.../<id>/evidence`, `.../<id>/code` | start a check, add to it, enter a code |
| `POST /v1/verify/show` | a signed QR code for one proof |
| `GET /v1/verify/keys` | the public keys, for checking without a network |
| `GET /v1/verify/organisations/<id>` | what §5.9 shows of an organisation |
| `/v1/verify/organisation/...` | people, groups, codes, renewals - for who may act |
| `/v1/verify/family/...` | children, requests, answers |

### 6.3 What moves

- **UltraAffiliates**: the checks already made become `identity`, `age` and
  `phone` proofs with the strength *seen*, their date and their operator.
  `activate` asks UltraVerify instead of a form, and the columns go after
  that. Affiliates moved this way go on being paid; new ones need *met*, and
  those there already are asked for it within the time of decision V9.
- **Publishers**: a publisher points at an `Organisation` or at an identified
  person. Those there today get six months (decision V9); nothing of theirs
  is taken down meanwhile.
- **The AI Pool** keeps its institutions and adds the UltraVerify id.

### 6.4 What is not needed

No new third-party library in phases 1 to 4: Django, `cryptography` and
Pillow are there. The proof of a domain is a file on the website
(`/.well-known/ultraverify.txt`) and not a DNS record, because Python reads
DNS records only with another library. Joining eduGAIN needs a SAML library
or a bridge, and the wallet needs its own protocol; both are weighed in their
phases.

---

## 7. Questions for a lawyer

| # | Question |
|---|---|
| L1 | A data-protection impact assessment (GDPR Art. 35) is almost certainly needed: children, identity data, many people. Who writes it? It has to exist before each phase, for the data that phase adds |
| L2 | GDPR Art. 8: is the declaration of an identified adult (§5.5) a *reasonable effort*? Which age applies in each country, by residence or by where the service is? |
| L3 | § 20 of the German identity card act: is the picture prepared on the device (§5.2) allowed? Does the same hold for passports and foreign documents? May a video call be recorded? (The proposal does not.) |
| L4 | Digital Services Act Art. 30: a marketplace must collect a trader's contact data, identity document or electronic identification, payment account, register entry and a self-certification, and keep them for six months after the contract **[search]**. Art. 29 exempts platforms run by micro and small enterprises **[search]**. Are we exempt? If not, may *met* replace the copy of the document, or does §5.8 need an exception for traders? |
| L5 | DSA Art. 28 and the Commission's guidelines of July 2025: a typed-in birthday is not regarded as a suitable age check, and proof is recommended for 18-rated content **[search]**. What do the shops have to do, and from which rating on? What does German youth-protection law add for games and films? |
| L6 | EU law lists "the issuance of electronic attestations of attributes" among the trust services, "normally provided for remuneration" **[search]**. Does UltraVerify become a trust service provider when it answers services that are not ours? What if it is free? |
| L7 | May the mark be called *verified* or *confirmed*, or is that misleading advertising where only a register entry was checked? |
| L8 | Schools: who is responsible for the data, the school or us? Is a data-processing agreement per school needed, and what do the states' school laws add? |
| L9 | Separated parents: is "freeze it as it is" (§5.5) the right answer? What must we do when a court order is shown? |
| L10 | How long must the record of a check be kept, and how long may it be? |
| L11 | Other countries: the USA (COPPA), the United Kingdom, Switzerland |

---

## 8. Phases

| Phase | What | Needs first |
|---|---|---|
| 0 | The owner's decisions for phase 1 (§9). L1 for phase 1, L3, L4, L7 and L10 | - |
| **1 - Organisations** | The module, its key, its role and its address. All six kinds of organisation with the three questions, letters, VIES and domains; the video call, for whoever acts for an organisation or sells alone; the operator's queue; the public page and the mark; publishers connected | Two-factor sign-in required for verifiers |
| **2 - People, and the application** | Identity and age for everybody, by video call or picture; the scopes and the consent page; `Apps/UltraVerify` with *My proofs*, *Check*, *Organisation* and *Get verified*; UltraAffiliates moved over | L1 for everybody's data |
| **3 - Schools and universities** | Groups, codes, code sheets; domain addresses; the offer for schools; the AI Pool connected; then the university login and VIDIS | Phase 1; L1 for pupils, L2, L8; a contract with DFN-AAI and with VIDIS |
| **4 - Families** | Children's accounts, guardians, requests; age ratings that act | Accounts without an email address; L1 for children, L5, L9 |
| **5 - The state's own proofs** | The identity wallet, the EU age proof, the business wallet when it exists; outside services if V10 says so | Registration as a service that asks; L6 |

Phase 1 touches no child, and no private person except those who act for an
organisation or sell alone. It keeps promise 1 of §3 and is useful alone. Phases 3 and 4 do
not depend on each other and can change places.

**What it costs to run**, apart from hosting: an operator's time for every
organisation and every video call, a letter per organisation, a text message
per phone number. Letters are sent by hand at first: the queue prints them.

---

## 9. Decisions for the owner

| # | Question | Recommended |
|---|---|---|
| **V1** | A module of the portal, or a server of its own? | **A module**, built to be moved out (§6.1) |
| **V2** | Who checks people's identity: our staff, a commercial service, or only the state's wallet? | **Our staff by video call**, the wallet as soon as Germany's can be used. A commercial service only when the numbers demand it |
| **V3** | Children's accounts: from which age, and up to when is a guardian needed? | **No lower limit; a guardian below the age of the child's country** (Germany 16), and for age ratings and purchases until 18 |
| **V4** | What must a guardian show? | **Their own identity and a declaration.** No birth certificate |
| **V5** | Who has a public mark? | **Organisations always, adults if they want, children never** |
| **V6** | What does a check cost? | **Nothing**, for everybody, in phases 1 to 4. Charging would also bring question L6 forward |
| **V7** | Which countries first? | **Germany, then the EU.** Organisations from elsewhere are decided by hand, one by one |
| **V8** | Does "administration" mean public authorities? | **Yes** (§2) |
| **V9** | Who has to be verified, and from when? | **New publishers, merchants and affiliates at once; those there already within six months.** Nobody else, except for what they themselves want to use |
| **V10** | May services outside ULTRA OS ask UltraVerify? | **Not before phase 5**, and only after L6 |

V1, V2 and V5 to V9 are needed for phase 1. V3, V4 and V10 can wait for their
phases.

---

## 10. Acceptance tests

**Phase 1**

- An application that names an existing company sends its letter to the
  address in the register entry the operator recorded, and to no address from
  the application.
- A code from a letter works once, for 60 days, for its case alone; after
  five wrong tries it is dead.
- An organisation is not `confirmed` while one of the three questions is
  open, whoever tries. A university or a public authority is not confirmed by
  one operator, nor by the same one twice.
- A VAT id that is valid but belongs to another name is shown as a mismatch
  and confirms nothing. VIES being unreachable leaves the case waiting and
  refuses nobody.
- An `admin` without the `verifier` role cannot open a sealed field. A
  verifier without a second factor cannot either. Each opening is in the
  audit log.
- With the key taken away, no page and no database query shows a name or a
  birthday, and everything that does not need one still works.

**Phase 2**

- After a decision, the picture is gone from the disk and from the database,
  and a daily job proves it for every case older than 14 days.
- A service that asks for `age_18` gets the same answer for a person of 17
  and for a person without a proof.
- Changing the display name removes the mark until the names match again.
- A QR code is refused after five minutes, with a changed byte, and with a
  signature by an unknown key - without a network.

**Phase 3**

- No table holds a pupil's name. A search of the whole database for the names
  on a test class's sheet finds nothing.
- A code gives one membership; a school that loses its confirmation loses its
  members' proofs with it.

**Phase 4**

- A child's account is never named as a child's on any page or in any answer,
  except to its guardians.
- An adult who was only *seen* cannot become a guardian.
- On the first day of the month after the 18th birthday, the link is gone and
  both were told.
- Two reports of a wrong guardian freeze the link once and leave it as it
  was.

**Every phase**

- An erased account leaves no proof, no sealed field, no evidence and no
  guardianship behind.

---

## 11. What was not checked

- **No outside page could be opened from this environment** except Google's
  on developer verification. Everything marked **[search]** should be read at
  its source before it is relied on, the legal points first.
- **Sources disagree** on Germany's wallet: one gives 2 January 2027, others
  say only "2027". They also disagree on the age of consent in Denmark (13 or
  15).
- **Not found:** whether DFN-AAI takes a company as a service and on what
  terms; what VIDIS costs a provider; whether VIES's newer interface returns
  the reference number; what registering for the wallet costs.
- **Not estimated:** how many checks to expect. V2 depends on it.

Where the outside facts come from:

- [EUDI wallet, state by country](https://eudigo.eu/en/eudi-wallet-deadlines/),
  [Euronews, 2026-12-24](https://www.euronews.com/2026/12/24/europes-labour-mobility-plan-relies-on-a-digital-wallet-but-is-your-countrys-wallet-ready),
  [German reference for services that ask](https://bmi.usercontent.opencode.de/eudi-wallet/developer-guide/rp/pid_reference/)
- [EU age verification blueprint](https://ageverification.dev/),
  [the guidelines on minors, text](https://www.agcom.it/sites/default/files/media/allegato/2025/EU%20Guidelines_for_minors_online_28%20DSA.pdf)
- [European business wallets, Council, 2026-12-11](https://www.consilium.europa.eu/en/press/press-releases/2026/12/11/european-business-wallets-council-and-parliament-strike-deal-on-digital-tools-to-simplify-interactions-with-public-authorities/)
- [DSA Art. 29](https://dsa-library.com/article/29/),
  [DSA Art. 30, a guide](https://www.sorena.io/artifacts/eu/digital-services-act/marketplace-trader-traceability)
- [eIDAS Regulation, consolidated](https://eur-lex.europa.eu/eli/reg/2014/910/2024-05-20/eng)
- [§ 20 PAuswG](https://www.gesetze-im-internet.de/pauswg/__20.html)
- [EDPB on consent](https://www.edpb.europa.eu/system/files/2026-11/edpb_guidelines-at-a-glance_consent-regulation_en.pdf),
  [CNIL on parental consent](https://www.cnil.fr/en/recommendation-7-check-age-child-and-parental-consent-while-respecting-childs-privacy)
- [Android developer verification](https://developer.android.com/developer-verification/guides/faq)
- [Bluesky verification](https://bsky.social/about/blog/04-21-2025-verification)
- [VIDIS for service providers](https://www.vidis.schule/Whitepaper-Service-Provider),
  [DFN-AAI](https://doku.tid.dfn.de/en:aai:about)
- [OpenID Connect for Identity Assurance](https://openid.net/wg/ekyc-ida/specifications/)
- [VIES reference number](https://dev.to/iurii_rogulia/vies-consultation-number-what-it-is-and-how-to-store-it-2g0g),
  [German register, limits](https://implisense.com/de/ueber-uns/blog/handelsregister-api),
  [GLEIF](https://www.gleif.org/en/lei-data/gleif-api),
  [ROR](https://ror.org/about/),
  [German school directories](https://www.bildungsserver.de/schuladressverzeichnisse-der-statistischen-landesaemter-11341-de.html)

---

## 12. Phase 1 as built

What was decided while building, where this document said nothing or something
else:

- **After the six months of V9 only what is new waits.** A publisher who is
  not verified by then keeps everything on sale and goes on publishing updates;
  a new app or product waits. The months count from the first day UltraVerify
  was on.
- **The letter goes out in every case**, for universities and authorities too.
- **VIES names nobody for some countries**, Germany among them. *Valid* alone
  proves nothing then; an operator can accept the VAT id and writes down why.
- **Notes are sealed** like names: what an entry says of who may act, who
  signed an authority, how a VAT id is known to be theirs. §5.8 had the first
  in clear text.
- **Silence ends a confirmation.** When one is looked at again and the
  organisation does not answer for 90 days, it is not confirmed any more: one
  of the three questions is open.
- **Nothing is renewed on an identity check that ran out.** Somebody whose
  authority was checked needs one that holds. Until then a check past its day
  takes nothing away.
- **Another person on the same account** acts for nobody the first one acted
  for. The verifier says which it is when a second call shows another name.
- **An invitation is good for the address it went to**, not for whoever has
  the link.
- **A mark needs somebody.** An organisation nobody acts for any more is not
  confirmed; a publisher shows the mark while one of its owners acts for the
  organisation.
- **The shops' *Verified* badge** meant that a VAT id had been typed in. With
  UltraVerify on, the mark takes its place.
- **Affiliates were not moved yet**, and the scopes of §5.6 and the calls of
  §6.2 other than `GET /v1/verify/organisations/<id>` were not there: they came
  with phase 2 (§13).
- **The tables can have a database of their own** from the start
  (`ULTRASTORE_PORTAL_VERIFY_DB`), the first step of moving out (V1).

**Still to be seen:** VIES's real answers (no outside address could be reached
from the build environment; `ultrastore-portal verify vat <id>` shows them), and
how many checks an operator gets through in a day (V2 depends on it).

---

## 13. Phase 2 as built

What was decided while building, where this document said nothing or something
else:

- **From 16 on.** §5.5 keeps children away from documents; a person of 16 or 17
  may be checked, by their own choice, because a service may ask for `age_16`.
  They have no mark, and no organisation is confirmed for them. Consent of a
  person under 18 is a question for the lawyer (L1).
- **Asking twice tells nothing.** §5.6 says that a "no" is never sent. Built, it
  goes further: the scope is left out of what was granted without a reason, the
  same for too young, not checked, checked too weakly and not willing.
- **What a service was told is looked up, not carried.** The claim is in no
  token a service keeps, so taking it back ends it at once. And a yes ends with
  the proof it was given for: after a deletion, with another name on the next
  document, or with another person at the account, the person is asked again.
- **The affiliate programme learns no name.** §5.10 had it read the name and the
  birthday for the payout. It gets a yes or no, whether the payouts go to the
  checked name, and a keyed hash by which a second profile is found. What it had
  written down itself was moved and deleted there.
- **Nothing of an affiliate's stops after the six months of V9.** They are asked
  by mail and once more a month before the end; the operator's list says who was
  not met. What is to happen then is the owner's to say.
- **The programme's own check stays in the code**, because UltraVerify can be
  switched off.
- **A telephone number is not kept**: a keyed hash and its last two digits. The
  affiliate programme, which pays and has to reach people, has the number.
- **A code has one spelling.** The last character of a signature in base64 has
  bits to spare; a code written with others is refused, by the portal and by the
  application, so that *changed by one byte* holds for every byte.
- **The name on a code is the first name and an initial**, which is why the
  name is now kept in two parts.
- **The document's number is covered by the person**, not by a program: a
  program that finds the number would have to read the document.
- **No page for a person to be found by.** The mark leads to a page that says
  what was checked and when; there is no search, and no list of people.

**Still to be seen:** everything §12 names, and in addition how a code reads
with real telephones and cameras (the tests read it from pictures), and the
application on Windows and macOS.
