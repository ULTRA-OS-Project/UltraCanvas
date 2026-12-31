- **An affiliate's phone code has limits that hold.** Every text is the
  operator's money, and the only limit was three an hour for one address and
  one of the portal's worker processes - nine in practice, and none at all
  from the next address. The texts that went out are now written down and
  counted in the database: three in a day to one number whichever profile
  asks, ten in thirty days for one profile, and 100 in 24 hours all together
  (`TEXTS_PER_DAY`), past which the store sends none, writes it into the audit
  log and mails `TEXTS_ALERT_EMAIL` once a day. A text the gateway did not
  take is not counted. `POST /v1/affiliates/me/phone` answers `429` when a
  limit is used up. Adds migration `affiliates.0007_texts_sent`.
