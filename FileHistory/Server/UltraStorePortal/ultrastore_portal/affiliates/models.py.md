# Server/UltraStorePortal/ultrastore_portal/affiliates/models.py

- **0.30.0** Commission.awaits_delivery
- **0.13.0** the rest of phase 3: a ban's settlement (Commission.FORFEITED, Sanction.settled_*); the self-billed credit note of a payout (AffiliatePayout.document_*); paying through Skrill (AffiliateProfile.skrill_email, AffiliatePayout.skrill_email); the merchant's report (AffiliateReport); the risk score the daily maintenance writes (AffiliateProfile.risk_*)
- **0.12.0** phase 3, the money: Holdback; a payout is made for what is due up to a day and marked paid afterwards (state, until); a commission's approved_on, the line a reversal takes back and what of it the holdback covered
- **0.11.0** phase 2: Binding, OrderVisit; an Attribution's and a Commission's basis may be the bound customer
- **0.10.0**
