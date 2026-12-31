# Privacy declaration — UltraVerify

**Version 0.1 (draft for legal review) · 31 December 2026**

This declaration explains what personal data **UltraVerify** processes, who
receives it and why, and what rights you have under the General Data
Protection Regulation (GDPR). UltraVerify is the service at
[verify.ultraos.eu] with which ULTRA OS Development GmbH checks who is behind
a company, a sole trader, an association, a school, a university or a public
authority, and who may act for it.

It is published at www.ultraos.eu. It does not cover your ULTRA OS account,
UltraStore, or the website; each of those has a declaration of its own.

> **Review status.** This text was drafted from the source code of the portal
> 0.35.0, in which UltraVerify is switched off. The items in square brackets
> (`[…]`) must be filled in, and the whole text must be reviewed by a lawyer
> before it is published. The open questions are L1, L3, L4, L7 and L10 in
> the project's repository (Docs/Research/UltraVerifyDesignProposal.md, §7).

## 1. Who is responsible

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Germany

E-mail: [privacy@ultraos.eu]  
Managing director(s): […]  
Commercial register: […]  
Data protection officer: [name and contact, or "none, because none is
required" - confirm in legal review]

## 2. The short version

- **A person decides on every check.** No program refuses anybody.
- We look at your identity document **in a video call**. We do not record the
  call, take no picture of the document and do not write down its number.
- Your **name and birthday** are kept encrypted. Only members of our staff
  with a special role and a second sign-in factor can open them, only for a
  check that is open, and each time is logged.
- A paper you send is encrypted, and deleted as soon as it is decided on,
  after 14 days at the latest.
- The public page of an organisation names no person who acts for it. **If you
  are a sole trader, your name is the organisation's name and is shown there.**
- You can delete your identity check yourself at any time.
- We do not sell your data, show no advertising here and build no profiles.

## 3. What UltraVerify stores on our servers

| Data | What it is | How long |
|---|---|---|
| Your account | The number of your ULTRA OS account; its name and e-mail address stay with the account | While the check or the proof exists |
| Your application | The organisation's kind, name, country, register and number, its VAT id and website if you name them, your position, and how you may act for it | [Until your account is erased; a shorter period for refused and lapsed checks is to be decided - L10] |
| The register entry | The name, register, number and address of the organisation as the official register has them, and when we read it. For a sole trader this can be the name and the home address of a person | While the organisation is known to us [L10] |
| What our staff note | For example who is named in the entry, who signed an authority, or how we know that a VAT id is yours. Encrypted (3.1) | Until it is replaced, you delete your identity check, or your account is erased |
| The letter | The address it went to, when, a fingerprint (hash) of its code, and wrong tries | With the check |
| Your identity | Your name and birthday as your document has them, encrypted (3.1). The kind of document, the country that issued it, its last day, when we met you, and which member of our staff did. A fingerprint of name, birthday and country made with a secret key, to notice when one person uses several accounts | Until you delete it, a new check takes its place, or your account is erased. It is not deleted by itself when your document runs out [confirm - L10] |
| The video call | When it suits you, the time, and the address of the call. **No recording, no picture, no document number** | With the check |
| Papers you send | A written authority as PDF, PNG or JPEG, encrypted | Until it is decided on, 14 days at most |
| Messages | Our questions, your answers, a refusal with its reason and your reply | With the check |
| Who acts for an organisation | Your account's number, on what basis, since when and until when | Until your account is erased |
| An invitation | The e-mail address of somebody asked to act for an organisation as well | Until it is accepted, 14 days at most |
| Audit log | Which member of our staff did what and when, with numbers in place of names | [period - L10] |

### 3.1 How sensitive data is protected

Names, birthdays, papers and our staff's notes about people are encrypted
(AES-256-GCM) with a key that is in no database and in no backup of one. The
connection to the service is encrypted (TLS).

### 3.2 Who can read this data

- **Everybody**: the public page of a *confirmed* organisation - its name,
  kind, country, register and number, its proven website, since when it is
  confirmed, and what we checked. Not its address, and nobody who acts for it.
- **Members of our staff** see the checks. Encrypted data opens only for the
  role *verifier* with a second sign-in factor.
- **Those who act for the same organisation** see the name of your account and
  since when you act for it.
- **UltraStore** learns whether you were identified and which confirmed
  organisations you act for, not your name or birthday.

### 3.3 Our role

ULTRA OS Development GmbH is the controller (Art. 4(7) GDPR). These companies
process data for us, under a contract (Art. 28 GDPR):

| Service | Processor | Place |
|---|---|---|
| Hosting | [name, address] | [Germany / EU] |
| Sending e-mails | [name, address] | [EU] |
| The video call | [name, address] | [EU; for a country outside the EU, the safeguard] |

## 4. Why we process it, and on what basis

| Purpose | Legal basis |
|---|---|
| Checking the organisation you applied for and your authority to act for it, and showing the result | Art. 6(1)(b) GDPR for a sole trader; for somebody who acts for an organisation Art. 6(1)(f): our interest, and that of buyers, in knowing that a seller is who they say they are [confirm] |
| What a marketplace has to know about its sellers | Art. 6(1)(c) GDPR with Art. 30 of the Digital Services Act [if it applies to us - L4] |
| Noticing the same person behind several accounts, look-alike names and misuse; the audit log | Art. 6(1)(f) GDPR: preventing fraud |

Without this data we cannot confirm the organisation. A new publisher in
UltraStore has to be verified; everything else in ULTRA OS can be used
without.

## 5. Other servers UltraVerify contacts, and why

### 5.1 VIES, the European Commission's service for VAT ids

If you name a VAT id we ask VIES (`ec.europa.eu`) whether it is valid and
whose it is, when you apply and every six months. We send the VAT id and our
own. We keep the answer: whether it is valid, the name, the time and the
reference number.

### 5.2 The organisation's website

If you want to prove a website, our server reads the file
`/.well-known/ultraverify.txt` on it, when you press *Check it now* and every
six months. The website sees our server's address, not yours.

### 5.3 The post

The letter goes by post [company] to the organisation's address in the
register.

### 5.4 Links for our staff

Our staff open registers in their own browser and type in what they look for:
the organisation's name or number.

## 6. What we do not do

- No face recognition, and no decision by a program (Art. 22 GDPR).
- No copy of an identity document, and no document number.
- No telemetry and no analytics on UltraVerify's pages.

## 7. Your rights

You have the right of access (Art. 15 GDPR), to rectification (Art. 16), to
erasure (Art. 17), to restriction of processing (Art. 18) and to data
portability (Art. 20).

**Right to object (Art. 21 GDPR): where we process data on the basis of our
legitimate interests, you can object at any time on grounds relating to your
particular situation.**

- **Your identity check** you delete yourself, on UltraVerify's page under
  *Your identity*. Your name and birthday are deleted at once, and with them
  our staff's notes. You then act for no organisation any more, and one nobody
  else acts for is not confirmed any more.
- **Everything** UltraVerify keeps about you goes when your ULTRA OS account
  is erased. The entry of an organisation somebody else acts for stays, and in
  the audit log the number your account had.
- **A refusal** has a reason, and you can reply to it once; another member of
  our staff then decides.
- For everything else write to [privacy@ultraos.eu]. We answer within one
  month.

You can complain to a supervisory authority (Art. 77 GDPR), for example at the
place where you live. The one responsible for us is the Landesbeauftragte für
Datenschutz und Informationsfreiheit Nordrhein-Westfalen, Kavalleriestraße
2–4, 40213 Düsseldorf, Germany.

Backups of our databases can contain deleted data until they are replaced,
after [period] at the latest.

## 8. Children

UltraVerify in this version checks nobody under 18. If the document shown in
the call is that of somebody younger, nothing is written down.

## 9. Changes to this declaration

We update this declaration whenever the data flows of UltraVerify change. The
version and date at the top identify the current text; earlier versions are
available in the project's source repository.
