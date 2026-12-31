# Terms of service — ChatCube

**Version 0.2 (draft for legal review) · 30 December 2026**

These terms apply between you and **ULTRA OS Development GmbH** ("we") when you
use the messenger **ChatCube**. They are published at www.ultraos.eu. What
happens to your data is explained in the privacy declaration, which stands
beside them.

> **Review status.** This text was drafted from the source code and
> documentation of ChatCube 0.1.96 and its relay 1.18.0. The items in square
> brackets (`[…]`) must be filled in or decided, and the whole text must be
> reviewed by a lawyer before it is published. The open questions, and what is
> still missing before these terms can be put in force, are listed in the
> project's repository (Docs/Legal/Terms/README.md).

**The short version** (to help you read; what counts are the sections below):

- ChatCube is free of charge. Only more storage for large files costs money,
  if you want it (section 6).
- Your messages are end-to-end encrypted. We cannot read them, and we cannot
  give you back a key or a password you lost.
- Be at least [16] years old, and do not use ChatCube to harm others. We do not
  tolerate abuse, and we act on reports.
- ChatCube cannot make emergency calls.
- You can stop at any time.

## 1. What these terms cover

1.1 They cover the **ChatCube application** and the **ChatCube relay** at
`relay-chatcube.ultraos.eu`, the server we run for it. The relay registers
your ChatCube ID, sets up connections and calls, and keeps messages for people
who are offline.

1.2 They do not cover:

- **other messengers** you connect to ChatCube, such as Telegram, Matrix or
  Signal (section 9);
- **relays run by others.** If you enter one in the settings, its operator's
  rules apply to it;
- your **ULTRA OS account and the ULTRA OS Cloud**, which have terms of their
  own [link]. Section 6 tells you what they mean for ChatCube.

1.3 The software of ChatCube and of the relay is **open source** (MIT License).
That licence gives you the right to use, change and share the software, and
nothing in these terms takes it away. These terms are about the service we run
and about how you use it.

## 2. How the contract is made

2.1 The contract for the use of the relay is made when you accept these terms
and create a ChatCube ID on our relay with *Create my ChatCube ID*. The
application shows you these terms and the privacy declaration before that, and
asks you to confirm the most important rules of section 7 one by one. The relay
keeps which version you accepted, and when.

2.2 If you use ChatCube without our relay, no contract about the relay is made.
Sections 5, 7, 9, 13 and 14 then apply as far as they concern the application.

2.3 The contract can be made in German or English. We do not store the text of
the contract for you individually. You can read these terms at any time in the
application (*Settings > Extras > About*), and read and save them at [address],
earlier versions included.

## 3. Who may use ChatCube

3.1 You must be at least **[16] years old**. If you are not yet of full age,
your parents or guardians must agree to these terms.

3.2 Give an e-mail address and a phone number that are yours. Your display name
need not be your real name, but it must not make others believe you are
someone you are not.

3.3 We may refuse a new ID to somebody whose use we ended for a serious reason
(section 8.5).

## 4. What ChatCube offers

4.1 With a ChatCube ID you can exchange messages, pictures and files with other
people, write in groups, and make voice and video calls. Messages, files and
calls between ChatCube users are end-to-end encrypted.

4.2 The application and the relay are **free of charge**. We show no
advertising.

4.3 To keep the service working for everybody, there are limits. At present:

| | |
|---|---|
| A message waits on the relay for a device that is offline | up to 30 days, then it is deleted |
| Files sent through ChatCube itself | up to 64 MB each; larger ones: section 6 |
| Members of a private group / a public group | up to 64 / 256 |
| Devices linked to one ID, beside the main one | up to 5 |
| Messages to somebody who has not accepted you yet | up to 30 a day, to at most 50 such people a day |

We may change these limits under section 11.

4.4 What you should know before you rely on ChatCube:

- **No emergency calls.** ChatCube is not a telephone service. You cannot reach
  112, 110 or any other emergency number with it.
- **On phones and tablets, messages and calls arrive only while ChatCube is
  open**, because it uses no push service yet.
- Calls need a network that allows them, and functions differ between devices
  and systems.
- **Your chats are on your devices only.** We have no copy and cannot restore
  them. Make backups of what matters to you.
- *Delete for everyone* asks the devices of the others to delete a message. We
  cannot promise that every copy disappears.

## 5. Your ChatCube ID, your key and your devices

5.1 Your ChatCube ID is a cryptographic key on your device. **Whoever has the
key can act as you.** Protect your devices, set a password if others can get at
them, and never give away your key, your password, the six words of a spare
key, or a pairing code.

5.2 **We cannot replace a lost key or a forgotten password.** You can prepare
for that yourself, with a spare key on a second device, a backup, or account
recovery.

5.3 **Account recovery** is off until you turn it on. The relay then keeps a
copy of your key, which we could technically open. We use it only to return
your ID to you. Whoever can read your e-mail can then recover your ID, so
protect your mailbox as well.

5.4 If a device is lost, or you believe somebody else uses your ID, log the
device out or remove it at once (*Settings > Networks > Devices*). If you
cannot, tell us.

5.5 An ID is for you, or for the company or organisation you act for. Do not
sell or rent it.

## 6. Large files and storage plans

6.1 A file over 64 MB is sent through the **ULTRA OS Cloud**, the online storage
of an ULTRA OS account. ChatCube encrypts the file on your device before it is
stored there. To *send* such a file you need an account with a storage plan;
to *receive* one you need neither.

6.2 **Free storage.** Every ULTRA OS account has a free amount of online
storage, currently **5 GB** (30 December 2026). Sending files over 64 MB with
ChatCube is **not part of the free amount** at present.

6.3 **Paid plans** give your account more storage in all, by the month or - 
where offered - by the year, and let ChatCube send files of currently up to
**2 GB** each. A plan's size is all of the account's storage, the free amount
included.

6.4 **The current free amount, the plans on offer and their prices** are always
at **<https://store.ultraos.eu/storage/>**. We do not repeat the prices here,
because they can change; what the store shows you when you order is what
counts. Prices shown to consumers include VAT. How much your own account has and
uses, ChatCube shows under *Settings > Networks > Cloud storage*. [The page and
the plans appear once the storage is switched on in the store. Until then this
section must not be published.]

<div id="storage-plans" data-lang="en"></div>

6.5 A plan is a contract of its own. You order it in the UltraStore with your
ULTRA OS account, never by using ChatCube, and the terms and the information
about your right of withdrawal shown with the order apply [UltraStore's terms
for customers and withdrawal notice: still to be written, then link]. In short:

- It renews for the period you chose until you cancel. You can cancel at any
  time on the storage page, for the end of the period you paid for.
- **If we change a plan or its price, that is for new orders.** Your running
  plan keeps its size and its price.
- A larger or smaller plan is a new order. The old one ends with its paid
  period; the rest of it is not refunded. Your statutory rights are not
  affected.
- When a plan ends, your account has the free amount again. **Nothing you
  stored is deleted for that reason**; you can fetch, move and delete it, but
  store new files only when there is room.

6.6 A large file stays in your storage, and counts there, until you delete its
message for everyone or until the time you set in ChatCube has passed. After
that the others can no longer fetch it.

## 7. What you may not do

7.1 You are responsible for what you send, for the names and descriptions you
choose, and for the groups you own. Use ChatCube only within the law, and
respect the rights of others.

7.2 You may not use ChatCube to:

- send, offer or ask for depictions of the sexual abuse of children, sexualise
  anyone under 18, or approach minors for sexual purposes;
- threaten people, or promote or call for violence against any person or group;
- spread racism or hatred: attack people for their origin, skin colour,
  religion, gender, sexuality or disability;
- sell, buy or arrange drugs, weapons or other forbidden goods;
- plan, finance, praise or recruit for terrorism or other serious crimes;
- harass, stalk, blackmail or bully people;
- publish intimate or private material of others without their consent;
- defraud people, pretend to be somebody else, or steal passwords or data;
- spread malware;
- send unwanted advertising or mass messages, or create IDs in bulk;
- infringe copyrights, trademarks or other rights.

**We do not tolerate such content or people who abuse others.** The application
asks you to confirm these rules, in short, before your ID is made; what counts
is this list.

7.3 You may not attack or overload the relay, get around its limits or blocks,
or collect data about other people from it. Looking for security flaws in good
faith is welcome: use only accounts of your own, touch no data of others, and
tell us at [security@ultraos.eu] first.

7.4 You may use ChatCube at work. You may write your own software for the relay
as long as it follows these terms and the relay's limits.

## 8. Protection from unwanted contact, reports, and what we do

8.1 **What you can do yourself.** Somebody new can only ask to chat with you.
Until you accept, they cannot call you or see whether you are online. You can
delete the request or block the person at any time; they are not told.

8.2 **Groups.** The owner of a public group can remove and block members, and
is expected to do so when members break these terms.

8.3 **Reporting.** Tell us about illegal content or a breach of these terms with
***Report…*** in ChatCube: in the menu of a chat, of a message or of a request, and
at a public group. We can read none of your messages, so the report carries what
you choose: the reason, your words, and the text of the messages you report.
Pictures and files are never sent with it. The person is not told.

You can also write to **[abuse@ultraos.eu]**, for example without a ChatCube ID.
Please include:

- what happened, and why you consider it illegal or a breach;
- the ChatCube ID of the person, or the name of the public group;
- the messages or pictures concerned, as you saw them, with the time - **not in
  the case of depictions of child sexual abuse: do not copy or send those, but
  report them to the police**;
- your name and e-mail address, and that you make the report in good faith. For
  sexual abuse of children you can leave your name out.

ChatCube shows that your report has reached us; a report by e-mail we confirm by
e-mail. We decide without undue delay, with care and without favour, and tell you
the result by e-mail. *Report…* in the chats of other messengers goes to those
messengers, not to us.

8.4 **How we check.** We do not look through messages, and could not. We check
what we can see - display names, group names and descriptions, and technical
signs of misuse such as mass requests - and what is reported to us. A person
decides, not a machine. Only the limits in section 4.3 work automatically.

8.5 **What we may do.** If content is illegal or somebody breaches these terms,
we may, depending on how serious it is:

- ask the person to stop, or to change a name or description;
- take a public group off the list, or close it;
- restrict or block an ID on our relay for a time;
- end the contract (section 12.3) and block the ID for good.

We choose the mildest measure that works, and consider how serious the case is,
how often it happened, and the rights of everybody concerned, freedom of
expression included. Whoever repeatedly sends plainly illegal content, or
repeatedly makes plainly unfounded reports, can be excluded for an appropriate
time after a warning.

8.6 **We give reasons.** If we restrict you, we tell you by e-mail what we did,
why, on what legal or contractual ground, and how you can object - unless the
law forbids it. ChatCube shows the reason too when a blocked ID signs in.

8.7 **You can object.** Write to [abuse@ultraos.eu] within [six months]. A person
who was not involved in the first decision looks at it again where possible.
You can go to court at any time.

8.8 **Contact for authorities and users** under Articles 11 and 12 of the EU
Digital Services Act: [dsa@ultraos.eu], in German or English.

## 9. Other messengers

9.1 ChatCube can connect to other messengers with your own account there. You
need that account, and **the terms and privacy policy of that messenger apply**
between you and its operator. We are not a party to that and have no influence
on it.

9.2 ChatCube is an independent application. It is **not made, checked or
approved by Telegram, Signal, Matrix, Mastodon, Mattermost, Zulip or any other
messenger**; their names belong to their owners. For Telegram, ChatCube uses the
Telegram API and is part of the Telegram ecosystem.

9.3 An operator can change its interface, or restrict accounts that use other
applications. We cannot promise that a messenger stays connected, and we may
remove one when its operator or the law requires it.

9.4 Most of these messengers do not encrypt end to end in ChatCube. The
application shows it where they do.

## 10. Maps, translation and other content

10.1 Maps and places come from OpenStreetMap (© OpenStreetMap contributors).
They can be wrong; do not rely on them in an emergency.

10.2 Messages are translated by a machine on your device. Translations contain
mistakes. Do not base important decisions on them.

10.3 We are not responsible for websites that links in messages lead to.

## 11. Availability, updates and changes of the service

11.1 We run the relay with care, but not without interruption: maintenance,
faults and attacks happen. We announce longer planned interruptions where we
can.

11.2 We provide the updates that are needed to keep ChatCube in conformity with
the contract, security updates included, for as long as the law requires. Please
install them; ChatCube and the relay sometimes have to be updated together, and
an old version may then no longer sign in. If you do not install an update within
a reasonable time although we told you about it, we are not liable for a defect
that is due only to that.

11.3 We may change the service beyond that for a **good reason**: to adapt it to
new technology or more users, for security, against misuse, because of the law,
or to improve it. This costs you nothing extra, and we tell you clearly. If a
change impairs your use more than slightly, we tell you by e-mail at least
[30 days] ahead what changes, when, and which rights you have. You can then end
the contract free of charge within 30 days of our message or, if that is later,
of the change.

## 12. How long the contract lasts, and how it ends

12.1 The contract has no fixed term.

12.2 **You can end it at any time**, without a reason, by deleting your ID:

- in ChatCube on your main device, under *Settings > Extras > Delete my ID*; or
- without the application, at <https://relay-chatcube.ultraos.eu/delete-id>, with
  the confirmed e-mail address of your ID.

If neither is possible, write to [support@ultraos.eu]. What is deleted, and what
stays, is in the privacy declaration (section 7.2). Removing the application from
your device does not end the contract.

12.3 **We can end it** with [two months'] notice in text form. For an important
reason both sides can end it at once; for us that is above all a serious or, in
spite of a warning, repeated breach of section 7.

12.4 When the contract ends, your ID stops working on our relay and messages
waiting there are deleted. If you delete your ID in ChatCube, your key, your
contacts and your ChatCube chats are deleted on your devices as well: save what
you want to keep first. **A deleted ID cannot be brought back**, by us either.

12.5 A storage plan (section 6) and your ULTRA OS account are contracts of their
own and do not end with this one. Cancel them separately.

12.6 If we shut the relay down for good, we tell you at least [three months]
ahead. The software stays open source, and anyone can run a relay.

## 13. Rights to content and names

13.1 What you write and send is yours. You allow us only what the service
technically needs: to store it in encrypted form, pass it on to the recipients,
and delete it - and to show the names and descriptions you choose to the people
who are meant to see them.

13.2 The MIT License for the software gives no rights to our names and logos
"ChatCube" and "ULTRA OS" [confirm which marks are registered].

## 14. Defects and liability

14.1 If the service has defects, you have the rights the law gives you. Where the
rules for digital products apply to a consumer's contract (§§ 327 ff. of the
German Civil Code, BGB), nothing in these terms limits them.

14.2 We are liable **without limit** for intent and gross negligence, for injury
to life, body or health, under the German Product Liability Act, and as far as
we gave a guarantee or concealed a defect in bad faith.

14.3 In cases of slight negligence we are liable only if we breach an essential
duty: one that makes the proper performance of the contract possible in the
first place and on which you may regularly rely. Our liability is then limited
to the damage that is typical for this kind of contract and foreseeable.

14.4 Otherwise our liability for slight negligence is excluded. This also
applies in favour of our employees and those who act for us.

14.5 For lost data we are liable under these rules only for what it would have
cost to restore it from proper backups. This does not apply where section 14.2
applies.

14.6 For the software as open source, taken from the source code outside this
contract, the MIT License applies.

## 15. App stores

15.1 If you got ChatCube from an app store, the store's terms apply to the
download as well.

15.2 **Apple App Store.** This contract is between you and us, not with Apple.
We alone are responsible for the application and its content.

- You may use it on Apple devices you own or control, as Apple's Usage Rules
  allow, also through Family Sharing or volume purchasing. The rights the MIT
  License gives you in the source code remain.
- Apple has no duty to maintain or support it.
- If it does not meet a warranty, you can tell Apple, and Apple refunds the
  price, if you paid one. As far as the law allows, Apple has no other
  warranty obligation.
- We, not Apple, handle claims about the application: product liability, legal
  requirements, consumer protection, and claims that it infringes the rights of
  others.
- You confirm that you are not in a country under a US embargo, or on a US list
  of prohibited or restricted parties.
- You must comply with the terms of others that apply, such as your mobile
  contract.
- Apple and its subsidiaries are third-party beneficiaries of these terms and
  may enforce them against you.

## 16. Changes to these terms

16.1 We may change these terms for a good reason, for example a new law, a court
decision, a new function or a gap that has become apparent.

16.2 We send you changes in text form, by e-mail or in the application, at least
**six weeks** before they take effect, and show what changes. When you have to
agree, the application asks you for it, as it did when your ID was made.

16.3 **A change that affects the balance of the contract to your disadvantage
applies only if you agree to it.** Your silence is not agreement. If you do not
agree, the old terms continue; we may then end the contract under section 12.3.

16.4 Without your agreement we may only make changes that are purely to your
advantage, that describe a new function without affecting existing ones, or that
the law requires.

## 17. Law, disputes and final points

17.1 German law applies, without the UN Convention on Contracts for the
International Sale of Goods. If you are a consumer and live in another country,
you keep the protection of the mandatory rules of that country.

17.2 If you are a merchant, a legal person under public law or a special fund
under public law, the place of jurisdiction is [Olpe / Siegen]. For consumers
the statutory rules apply.

17.3 We are [neither willing nor obliged] to take part in dispute resolution
before a consumer arbitration board (§ 36 VSBG). [Confirm. A company
with ten or fewer staff on 31 December of the year before need not state this.]

17.4 If a provision is invalid, the others remain in force, and the law takes
its place.

17.5 These terms are available in German and English. If they differ, the
[German] version counts; for consumers, only as far as this does not put them at
a disadvantage.

## 18. Contact

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Germany

Managing director(s): […]  
Commercial register: […]  
VAT ID: […]  
E-mail: [support@ultraos.eu] · Telephone: […]
