- **The code that confirms a phone number can come through BudgetSMS** (relay
  1.16.0). Whoever runs a relay sets `CHATCUBE_RELAY_SMS=budgetsms` and the
  account's `CHATCUBE_RELAY_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`;
  `_FROM` is the sender the SMS shows (`ChatCube`). Twilio and the webhook
  stay. BudgetSMS' answer is read, not only its HTTP status, so an SMS it
  refused is logged with the reason, and the id of one it took is logged too.
  - The relay's own lines below a warning now reach its log; they were written
    nowhere.
