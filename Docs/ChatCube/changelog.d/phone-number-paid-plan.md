- **A phone number is confirmed only with a paid ULTRA OS Cloud plan.** The
  SMS with the code is paid for by whoever runs the relay, and until now any
  ChatCube ID could ask for five an hour - and an ID costs nothing to make:
  forty new IDs from one network address had the relay send 200 SMS to one
  number in under three seconds. That is how "SMS pumping" takes a service's
  money (the number belongs to whoever asks, and its carrier shares what the
  SMS cost). Now:
  - The relay (1.18.0) texts a code only for an ID whose owner pays for a
    plan. It knows no accounts, so the store's portal says it: a signed pass
    for one ChatCube ID, which ChatCube fetches with your ULTRA OS Cloud
    sign-in (*Settings > Networks > Cloud storage*) and shows the relay each
    time *Edit profile* opens. The pass says that the account pays and until
    when - not who you are.
  - Under the phone number, Edit profile says what is missing: sign in to
    your cloud account, or *See the plans* when it has none. A number typed
    before the plan was known gets its code as soon as it is.
  - One account stands for one ChatCube ID at a time. A plan that ends takes
    nothing away: a confirmed number stays confirmed.
  - Few SMS whatever happens: three codes a day to one number, ten in thirty
    days for one account, and a daily total for the whole relay
    (`CHATCUBE_RELAY_SMS_PER_DAY`, 200) past which it sends none and e-mails
    its operator.
  - **Updating a relay:** set `CHATCUBE_RELAY_PLAN_ISSUER` to the store's
    account address, or a relay that texted codes texts none afterwards.
    Numbers confirmed before stay confirmed.
- **Your ID back by your phone number.** If you cannot read your ID's e-mail
  address any more, *Recover my ChatCube ID* takes its confirmed phone number
  instead, and the relay texts the link. A number can come into other hands
  (a SIM swap, a number given to the next customer), so confirming that link
  does not hand the ID over at once: the relay waits a day. Meanwhile every
  device signed in to the ID asks *Stop the recovery?* and the ID's e-mail
  address gets a link that stops it. The computer that asked says when the ID
  arrives and signs in by itself then - also when ChatCube was closed in
  between. Two such links a day and five a month are texted to one number.
- The button under the recovery form reads *Send me a link*: the link comes by
  e-mail or by SMS, whichever you typed.
