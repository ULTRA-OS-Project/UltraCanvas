- **The code that confirms a phone number can come through BudgetSMS** (relay
  1.16.0). Whoever runs a relay sets `CHATCUBE_RELAY_SMS=budgetsms` and the
  account's `CHATCUBE_RELAY_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`;
  `_FROM` is the sender the SMS shows (`ChatCube`). Twilio and the webhook
  stay. BudgetSMS' answer is read, not only its HTTP status, so an SMS it
  refused is logged with the reason, and the id of one it took is logged too.
  - The relay's own lines below a warning now reach its log; they were written
    nowhere.
- **An e-mail or an SMS that could not be sent is said.** ChatCube waited for a
  confirmation link or a code that never came. The relay now waits for its mail
  server's and its SMS gateway's answer, and *Edit profile* says under the
  address or the number that nothing could be sent, with *Send again* in place
  of *Check* or the field for the code; saving a change and *Send again* say it
  too, and the status line does after signing in. In all languages.
  - Relay 1.16.0: `email_link_failed` and `phone_code_failed` in the profile
    (database versions 14 and 15), and 503 `not_sent` from `verify/resend`. An
    older ChatCube shows the latter's text; with an older relay, ChatCube is as
    it was. A mail server that takes longer than 20 seconds is not waited for:
    how it ended shows the next time the profile is read.
  - An address a mail server refused is no longer in the relay's log in full.
