# Server/UltraStorePortal/ultrastore_portal/billing/models.py

- **0.30.3** (2027-01-02) A refund asked for twice with the same key is made once; one's own purchase is always decided by a colleague
- **0.30.2** (2027-01-02) The day a subscription is cancelled and why, and downloads by the day
- **0.30.1** (2027-01-02) Support for UltraAdminSupport: people, orders and reports under /v1/support/, refunds above a limit asked for, a lost second factor taken off by two operators and 72 hours
- **0.30.0** Payment.waits_for
- **0.13.0** room for any provider's ids; recurring_end_due: a recurring payment the provider still has to end
- **0.12.0** an order of the store's own cloud storage (is_storage)
- **0.11.0** an order's buyer: the account that bought, when it is known
- **0.10.0** a payment's boost_amount: what of the publisher's share an affiliate's boost took (affiliates/services.py)
- **0.9.0** the buyer's country on an order; a payment's VAT and the payout it was paid in; VatRate, Invoice, Payout
- **0.7.0** a payment carries its split: the store's fee, and the publisher's share (split.py)
- **0.1.0**
