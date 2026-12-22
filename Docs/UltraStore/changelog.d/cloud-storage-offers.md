- **The store portal sells cloud storage** (portal 0.22.0). The operator sets
  how much every account has free and offers larger amounts for a price a
  month, a price a year, or both (`/operator/storage/`); an account buys one on
  `/storage/` as a subscription, with the receipt, the tax invoice and the
  renewals of any other purchase. A running subscription keeps its amount and
  its price; buying another amount ends the renewal of the one before; an
  account cannot be closed while its storage is renewed. No page and no offer
  is shown until the operator adds the first one.
- `GET /v1/storage` tells an application how much the signed-in account may
  keep, `GET /v1/storage/plans` what is free and what can be bought. The
  service that keeps the files is not connected yet
  (`Server/UltraStorePortal/README.md`, *Cloud storage*).
