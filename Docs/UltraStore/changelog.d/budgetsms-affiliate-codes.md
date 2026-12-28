- **The store portal texts an affiliate's code through BudgetSMS** (portal
  0.29.0). The operator sets the account in
  `ULTRASTORE_PORTAL_BUDGETSMS_USERNAME`, `_USERID` and `_HANDLE`; `_FROM` is
  the sender the text shows (`UltraStore`). They take the place of
  `ULTRASTORE_PORTAL_TEXT_GATEWAY_URL` and `_TOKEN`, which are not read any
  more. A text BudgetSMS refused says so on the affiliate's page, and the
  reason is in the portal's log.
