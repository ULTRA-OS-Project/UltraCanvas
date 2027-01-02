# Privacy declaration — UltraVerify

**Version 0.2 (draft for legal review) · 1 January 2027**

This declaration explains what personal data **UltraVerify** processes, who
receives it and why, and what rights you have under the General Data
Protection Regulation (GDPR). UltraVerify is the service at
[verify.ultraos.eu], and the UltraVerify application, with which ULTRA OS
Development GmbH checks who a person is and how old they are, and who is behind
a company, a sole trader, an association, a school, a university or a public
authority, and may act for it.

It is published at www.ultraos.eu. It does not cover your ULTRA OS account,
UltraStore, or the website; each of those has a declaration of its own.

> **Review status.** This text was drafted from the source code of the portal
> 0.36.0 and the application 0.1.0, in which UltraVerify is switched off. The items in square brackets
> (`[…]`) must be filled in, and the whole text must be reviewed by a lawyer
> before it is published. The open questions are L1 (now for everybody's data, not for publishers alone), L3, L4, L7 and L10 in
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
- We look at your identity document **in a video call**, or on **a picture you
  send**, whichever you choose. We do not record the call and do not write down
  the document's number. A picture is marked as a copy and its number covered on
  your own device before it is sent, and deleted as soon as it is decided on.
- **A service learns something about you only when you say yes**, and only the
  one thing: that you are 18 or older, not your birthday. You see who was told
  what, and can end it at any time. Nobody is told that you did *not* prove
  something.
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
| Your identity | Your name and birthday as your document has them, encrypted (3.1). The kind of document, the country that issued it, its last day, when and how we checked it, and which member of our staff did. A fingerprint of name, birthday and country made with a secret key, to notice when one person uses several accounts | Until you delete it, a new check takes its place, or your account is erased. It is not deleted by itself when your document runs out [confirm - L10] |
| A picture of your document | The picture as your device prepared it - marked, without its number, without the place and the device a camera writes into it - encrypted | Until it is decided on, 14 days at most; a daily check looks whether one is left |
| Your age | That you are 16 or older, or 18 or older; when and how we checked it, and which member of our staff did. Not your birthday: that is with your identity | Until you delete it, a new check takes its place, or your account is erased. It stays when your document runs out, and when you delete your identity check alone |
| Your telephone number, if you prove it | **Not the number**: a fingerprint (hash) made with a secret key, and its last two digits. Of a code we text you: its hash, when, and wrong tries | The number's until you delete it or your account is erased; a code's about a month |
| The mark beside your name, if you want it | That you want it, and a fingerprint of the name it stands beside | Until you take it off |
| Who was told | Which service was told which statement about you, for the first and the last time, and whether you ended it - not what the answer was | 24 months after the last time |
| A code you show | That you made one and for which statement, in the audit log. The code itself is not kept, and neither is who checked it | [period - L10] |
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
  If you switched the mark on: *Identity checked* beside your name under your
  reviews, and a page that says what was checked and when.
- **A service you said yes to**: what the consent page named - that you are 16
  or 18 or older, the name in your document, or the organisations you act for -
  how it was checked and when. So far only services of ULTRA OS can ask.
- **Whoever you show a code**: the one statement on it, your first name and the
  initial of your surname.
- **Members of our staff** see the checks. Encrypted data opens only for the
  role *verifier* with a second sign-in factor.
- **Those who act for the same organisation** see the name of your account and
  since when you act for it.
- **UltraStore** learns whether you were identified and which confirmed
  organisations you act for, not your name or birthday.
- **The affiliate programme** learns whether you were met and are an adult,
  whether your payouts go to the name that was checked, and a fingerprint by
  which it notices a second profile of the same person. Not your name or
  birthday. What the programme had written down of your document itself before
  is moved here and deleted there.

### 3.3 Our role

ULTRA OS Development GmbH is the controller (Art. 4(7) GDPR). These companies
process data for us, under a contract (Art. 28 GDPR):

| Service | Processor | Place |
|---|---|---|
| Hosting | [name, address] | [Germany / EU] |
| Sending e-mails | [name, address] | [EU] |
| Sending a code by text message (your number and the code) | BudgetSMS [company, address] | [EU] |
| The video call | [name, address] | [EU; for a country outside the EU, the safeguard] |

## 4. Why we process it, and on what basis

| Purpose | Legal basis |
|---|---|
| Checking the organisation you applied for and your authority to act for it, and showing the result | Art. 6(1)(b) GDPR for a sole trader; for somebody who acts for an organisation Art. 6(1)(f): our interest, and that of buyers, in knowing that a seller is who they say they are [confirm] |
| Checking your identity, your age or your telephone number when you ask for it, and showing it where you want it | Art. 6(1)(b) GDPR [confirm] |
| Telling a service what you allowed | Art. 6(1)(a) GDPR: your consent, which you can take back at any time under *Who was told*, with effect for the future |
| What a marketplace has to know about its sellers | Art. 6(1)(c) GDPR with Art. 30 of the Digital Services Act [if it applies to us - L4] |
| Noticing the same person behind several accounts, look-alike names and misuse; the audit log | Art. 6(1)(f) GDPR: preventing fraud |

Without this data we cannot confirm you or the organisation. A new publisher in
UltraStore has to be verified, and so has a new affiliate; everything else in
ULTRA OS can be used without.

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

### 5.5 The application on your device

The UltraVerify application speaks to UltraVerify and to your ULTRA OS account,
and to nobody else. It keeps on your device the public keys codes are checked
with; the sign-in is kept by UltraAccount. It uses the camera only while you
read a code, and keeps and sends no picture of it: a code is checked on your
device. The picture of your document is held in memory only until you send it.

## 6. What we do not do

- No face recognition, and no decision by a program (Art. 22 GDPR).
- No copy of an identity document that outlasts the decision, and no document
  number.
- No answer "no" to a service: it is told something, or nothing.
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
- **What a service is told** you end on UltraVerify's page or in the application,
  under *Who was told*. What it was told before, it may still have: ask it.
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

UltraVerify in this version checks nobody under 16. If the document is that of
somebody younger, nothing is written down. Nobody under 18 has the mark beside
their name, and no service learns from us that somebody is younger than it
asked. [Consent of persons under 18 - confirm, Art. 8 GDPR]

## 9. Changes to this declaration

We update this declaration whenever the data flows of UltraVerify change. The
version and date at the top identify the current text; earlier versions are
available in the project's source repository.
