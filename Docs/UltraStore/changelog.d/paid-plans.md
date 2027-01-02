- **The store can sell plans of our other services beside the cloud storage**
  (`Server/UltraStorePortal` 0.38.0, its README's *Paid plans*). `/plans/`
  lists everything there is to subscribe to - the cloud storage too - and what
  an account pays for, with its receipts and the way to cancel; a plan is
  bought by the month or the year, as the storage is. The operator makes the
  plans on `/operator/plans/`: a name, the prices, and what each allows an
  account, for UltraAI Cloud and for ChatCube Enterprise. `GET /v1/plans` is
  the list for applications. **None is on sale yet**: a product is sold only
  once the service behind it runs and the server names it
  (`ULTRASTORE_PORTAL_PLANS`).
