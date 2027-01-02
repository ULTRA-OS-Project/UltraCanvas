# Server/UltraStorePortal/ultrastore_portal/billing/services.py

- **0.13.2** (2027-01-02) A refund asked for twice with the same key is made once; one's own purchase is always decided by a colleague
- **0.13.1** (2027-01-02) The day a subscription is cancelled and why, and downloads by the day
- **0.13.0** any provider (providers/) in Skrill's place; a refund of everything ends the subscription's recurring payment, a provider's own refund and a dispute are taken in, and money paid twice goes back
- **0.12.0** an order at a price the caller names (open_order): the store's own cloud storage (storage/)
- **0.11.0** an order knows its buyer's account, and the last affiliate's link the buyer followed (`via`)
- **0.10.0** an order may carry an affiliate's link (`ref`); every payment is told to the affiliate programme (_record)
- **0.9.0** an order keeps the buyer's country; a payment carries its tax and gets its invoice or credit note (tax.py)
- **0.7.0** every payment is written with its split (split.py): the store's fee and the publisher's share; a refund and a chargeback give the fee back in proportion
- **0.1.0**
