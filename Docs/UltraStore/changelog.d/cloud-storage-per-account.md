- **The operator sees who uses how much cloud storage** (portal 0.32.0), on
  `/operator/storage/accounts/`: every account with what it keeps and what it
  may keep, the largest first, and lists of those that are nearly full, over
  their limit or stopped. Names of files are not shown.
- **One account can get an amount of its own**, more or less than everybody
  has free, for good or until a day. What somebody pays for is not taken away.
- **An account can be stopped from storing anything new.** Its files stay and
  can be fetched, moved and deleted; the person gets the reason by mail, on the
  storage page and in the application that wanted to store a file.
  The mail and the page name support@ultraos.eu for questions
  (`ULTRASTORE_PORTAL_SUPPORT_EMAIL`).
- Every such change needs a reason and stands in the audit log.
- **The cloud storage has its first offers**: Mini 20 GB for 0.99 EUR a month,
  Basic 100 GB for 2.49, Plus 500 GB for 9.99, Premium 1 TB for 19.99,
  Business 2 TB for 35.99 and Business Pro 10 TB for 179.99, beside the
  5 GB everybody has. They show once a storage is connected; a size a portal
  already offered keeps its price.
- **An offer has a name**, on the storage page, in the order, on the invoice
  and in `GET /v1/storage/plans`; the operator sets it with the prices.
