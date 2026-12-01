"""The self-billed credit note a payout is to the affiliate, and the
statement as a file.

An affiliate renders the store a service - advertising - and the store
pays for it. Where a business pays somebody who does not write invoices,
it writes the document itself: a **self-billed credit note** (a Gutschrift
in the German sense of §14(2) UStG), numbered in the same series as the
store's invoices so that the series has no gap, with the same seller
details on it. It is issued when the payout is made, so the operator
knows what to transfer:

- The payout's amount is the **remuneration before VAT**: the programme
  reckons every commission on net prices, and nothing in it is VAT.
- An affiliate who gave a **VAT id of the seller's country** is a business
  there: VAT at that country's rate is added on top and shown; the operator
  transfers the gross and deducts the VAT as input tax.
- A VAT id of **another EU country**: nothing is added; the note says the
  recipient owes the VAT (reverse charge, Art. 196 of the VAT directive).
- **No VAT id**: nothing is added; the note says the recipient showed no
  VAT id - a private person or a small business - and that the document
  shows no VAT for that reason.

The tax adviser's answer to the design's question T1 (whether a self-billed
document is right for every affiliate, and the small-business and DAC7
reporting rules) may change the notes or add a line; the mechanics stay.
Nothing is issued while the seller's tax details are not configured
(`billing/tax.py`), and nothing twice.

Version: 0.13.0
"""

from __future__ import annotations

import csv
import io
from decimal import ROUND_HALF_UP, Decimal

from django.conf import settings
from django.db import transaction
from django.utils import timezone

from ..billing import tax
from .models import AffiliatePayout, AffiliateProfile, Commission

CENT = Decimal("0.01")
ZERO = Decimal("0.00")


def vat_country(vat_id: str) -> str:
    """The country a VAT id names by its first two letters, or ""."""
    head = "".join((vat_id or "").split())[:2].upper()
    return head if len(head) == 2 and head.isalpha() and (head in tax.EU or head == "EL") else ""


def vat_for(profile: AffiliateProfile, amount: Decimal, day) -> tuple[Decimal, Decimal, str]:
    """The VAT the document adds to `amount` for this affiliate, with the note."""
    country = vat_country(profile.vat_id)
    seller = settings.SELLER_COUNTRY
    if not country:
        return ZERO, ZERO, "No VAT shown: the recipient gave no VAT id (a private person or a small business)."
    if country == "EL":   # Greece writes EL on its VAT ids
        country = "GR"
    if country == seller:
        percent, _ = tax.rate_for(seller, day)
        return percent, (amount * percent / 100).quantize(CENT, rounding=ROUND_HALF_UP), ""
    return ZERO, ZERO, f"Reverse charge: the recipient ({profile.vat_id.strip()}) owes the VAT (Art. 196 of Directive 2006/112/EC)."


@transaction.atomic
def issue(payout: AffiliatePayout) -> AffiliatePayout:
    """The payout's document, numbered in the invoices' series. Nothing
    while the seller's tax details are not configured, nothing for a payout
    of nothing, and nothing twice."""
    if payout.document_no or not tax.configured() or payout.amount <= 0:
        return payout
    profile = payout.affiliate
    day = timezone.localdate()
    percent, vat, note = vat_for(profile, payout.amount, day)
    who = profile.legal_name.strip() or profile.user.name or profile.user.email
    recipient = who + (f"\nVAT id {profile.vat_id.strip()}" if profile.vat_id.strip() else "")
    AffiliatePayout.objects.filter(pk=payout.pk).update(
        document_no=tax.next_invoice_number(day), document_issued=day, document_recipient=recipient,
        document_vat_percent=percent, document_vat=vat, document_note=note[:300])
    payout.refresh_from_db()
    return payout


def document(payout: AffiliatePayout) -> dict:
    """What the document page shows: the seller, the recipient, the one
    line and its sums."""
    return {"seller_name": settings.SELLER_NAME, "seller_address": settings.SELLER_ADDRESS, "seller_vat_id": settings.SELLER_VAT_ID,
            "recipient": payout.document_recipient, "net": payout.amount, "vat_percent": payout.vat_percent_text,
            "vat": payout.document_vat, "gross": payout.gross, "note": payout.document_note,
            "description": f"Affiliate commissions up to {payout.until.isoformat() if payout.until else payout.created.date().isoformat()}, "
                           f"payout {payout.pk}"}


def statement_csv(payout: AffiliatePayout, rows: dict) -> str:
    """The statement as comma-separated values, one line per row of it
    (services.statement gives `rows`): what a spreadsheet opens."""
    out = io.StringIO()
    writer = csv.writer(out)
    writer.writerow(["date", "product", "for", "campaign", "reckoned_on", "rate_percent", "commission", "held_back", "in_this_payout", "currency"])
    def basis(line: Commission) -> str:
        if line.basis == Commission.SUPER:
            return "share of " + (line.share_of.affiliate.handle if line.share_of_id and line.share_of.affiliate_id else "an affiliate")
        return "customer" if line.basis == Commission.BOUND_CUSTOMER else "link"
    for line in rows["earned"]:
        writer.writerow([line.created.date().isoformat(), line.order.app_name, basis(line), line.label, line.net, line.percent_text, line.amount,
                         line.held, line.payable, line.currency])
    for line in rows["back"]:
        writer.writerow([line.created.date().isoformat(), line.order.app_name, "given back", line.label, line.net, line.percent_text, line.amount,
                         line.from_holdback, line.payable, line.currency])
    for held in rows["releases"]:
        writer.writerow([held.released_on.isoformat(), held.commission.order.app_name, "released from the holdback", "", "", "", "",
                         held.left, held.left, held.currency])
    writer.writerow([])
    writer.writerow(["commissions", rows["commissions"]])
    writer.writerow(["held_back", -rows["held"]])
    writer.writerow(["given_back", rows["taken_back"]])
    writer.writerow(["released", rows["released"]])
    writer.writerow(["payout", payout.amount, payout.currency])
    if payout.document_no:
        writer.writerow(["document", payout.document_no, "vat_percent", payout.vat_percent_text, "vat", payout.document_vat, "gross", payout.gross])
    return out.getvalue()
