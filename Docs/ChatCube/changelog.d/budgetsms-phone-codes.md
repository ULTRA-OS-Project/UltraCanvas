- **The code that confirms a phone number can come through BudgetSMS** (relay
  1.16.0). Whoever runs a relay sets `CHATCUBE_RELAY_SMS=budgetsms` and the
  account's `CHATCUBE_RELAY_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`;
  `_FROM` is the sender the SMS shows (`ChatCube`). Twilio and the webhook
  stay. BudgetSMS' answer is read, not only its HTTP status, so an SMS it
  refused is logged with the reason, and the id of one it took is logged too.
  - The relay's own lines below a warning now reach its log; they were written
    nowhere.
- **A code that could not be texted is said.** ChatCube waited for an SMS that
  never came. The relay now waits for its gateway's answer, and *Edit profile*
  says under the phone number that the SMS could not be sent, with *Send
  again* in place of the field for the code; saving a number and *Send again*
  say it too, and the status line does after signing in. In all languages.
  - Relay 1.16.0: `phone_code_failed` in the profile (database version 14), and
    503 `not_sent` from `verify/resend`. An older ChatCube shows the latter's
    text; with an older relay, ChatCube is as it was.
