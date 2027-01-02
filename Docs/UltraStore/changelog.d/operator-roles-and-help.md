- **Several people can run the store, each with their part** (`Server/UltraStorePortal` 0.37.0, its README's *The operator's staff*). An operator has one or
  more of nine roles - new are *moderator*, *programmes*, *finance* and *analyst* - and each opens only its parts; before, every operator read everything.
  **After the update: `migrate`. Operators keep their role, but every operator now needs two-factor sign-in within 14 days**
  (`ULTRASTORE_PORTAL_OPERATOR_TWO_FACTOR_DAYS`): then neither the operator's pages nor the team's applications open without it.
  - An admin invites operators by mail and changes their roles on the new *Staff* page; the admin site is not needed for it any more.
  - Who has the role *support* gives back up to 50 euros on one order alone (`ULTRASTORE_PORTAL_SUPPORT_REFUND_LIMIT`); above it somebody with the role
    *finance* or *admin* decides.
  - A lost second factor is taken off by two operators, and only 72 hours after the person was told, who can stop it.
- **People ask the team for help, and get one conversation with an answer.** On the new page `/help/`, from UltraFeedback, or from *Get help* on a purchase, a
  suspended app or stopped storage. Who cannot sign in, or has no account, proves their email address with a link. Two years after it was solved, or after
  the last word in it, the words are removed (`ULTRASTORE_PORTAL_HELP_KEEP_DAYS`).
- **An account's storage is opened with its exact address and a reason**, which the audit log keeps; the list of who stores how much is for admins and auditors.
- A refund whose answer was lost on the way is not made a second time.
- **The team finds a conversation by any word in it**, its answers and notes included, and by a short word alone (*VM*). UltraFeedback Admin, which
  UltraAdminSupport replaces, is marked as retired in the list of apps.
- **Two figures are kept by the day from now on**: when a subscription stopped being renewed and by whom, and how often an app was downloaded on the store's
  pages.
