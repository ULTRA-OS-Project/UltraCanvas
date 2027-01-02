- **The team decides in its application as well as in the browser** (`Server/UltraStorePortal` 0.39.0, its README's *The desk*): publishers, releases, products,
  apps, affiliates, ads, payouts, tax, UltraVerify's checks and the audit log are answered under `/v1/desk/` for UltraAdminSupport, by the rules of the pages.
- **support@, abuse@, dsa@, privacy@ and security@ are read by the portal** and become conversations the team answers by mail from the same address. Nothing is
  done to an account because of a mail. **To switch it on**: `migrate`, an `ULTRASTORE_PORTAL_MAILBOX_…` for each mailbox, and
  `ultrastore-portal-mail.timer`; the mail server has to let the portal send from these addresses (*The mailboxes*).
- **UltraVerify's letter** has the organisation's name over its address, and the sender on one line.
