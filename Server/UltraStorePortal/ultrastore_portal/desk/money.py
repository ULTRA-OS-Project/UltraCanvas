"""Money on the desk: the publishers' and the affiliates' payouts, and tax.
The portal moves no money but through Skrill: a payout says what to pay and
where, somebody pays it, and it is marked paid here."""

from __future__ import annotations

import csv
import datetime as dt
import io
from decimal import Decimal

from django.conf import settings
from django.http import HttpResponse
from django.utils import timezone

from ..affiliates import documents
from ..affiliates import services as affiliates
from ..affiliates.models import AffiliatePayout, AffiliateProfile
from ..billing import paid_to, payouts, tax
from ..billing.models import Payout, VatRate
from ..store.models import Publisher
from ..store.services import audit
from .sheets import AMOUNT, DAY, LINE, Act, Asked, Field, Kind, Label, Listing, Refused, Row, Sheet, badge, facts, files, kind, money, notes, opens, percent, table, words
from .store import past

TONES = {"open": "wait", "paid": "good"}
STATES = (("open", Label("To pay")), ("paid", Label("Paid")), ("", Label("All payouts")))
REFERENCE = Field("reference", Label("The transfer's reference"), LINE, required=True, most=120)
NOTE = Field("note", Label("Note"), LINE, most=300)


def _waiting(model, who: str) -> dict | None:
    """Those a payout run passed over, because where their money goes was changed."""
    found = list(paid_to.waiting(model)[:50])
    if not found:
        return None
    return table(Label("These wait, because where their money goes was changed"), [Label("Who"), Label("Changed"), Label("Was due"), Label("Made from")],
                 [(opens(who, p.slug if who == "publisher" else p.pk, p.name if who == "publisher" else p.handle), p.paid_to_changed, p.payout_waits, p.payouts_from or Label("The next daily run")) for p in found])


def _where(payee, details: str) -> dict:
    """Where the money goes - what was known when the payout was made, or
    what is known now, with the day before which nothing is paid there."""
    if details:
        return words(Label("Where to pay"), details)
    now = payee.payout_details
    lines: list = [Label("There were no payout details when this was made.")]
    if now:
        lines += [Label("Now there are:"), *now.splitlines()]
    if payee.payouts_from:
        lines += [Label("They were changed lately. Pay nothing there before:"), payee.payouts_from]
    return notes(Label("Where to pay"), lines, "wait")


class _Payouts(Kind):
    """What both kinds of payouts have in common."""

    filters = STATES
    model: type = Payout
    payee = "publisher"

    def find(self, pk):
        return self.model.objects.select_related(self.payee, "created_by", "paid_by").filter(pk=pk).first() if pk.isdecimal() and len(pk) < 19 else None

    def name_of(self, payout) -> str:
        return payout.publisher.name if self.payee == "publisher" else payout.affiliate.handle

    def listing(self, user, state, words_, offset, limit):
        found = self.model.objects.select_related(self.payee).order_by("-pk")
        if state:
            found = found.filter(state=state)
        payees = Publisher if self.payee == "publisher" else AffiliateProfile
        waits = _waiting(payees, "publisher" if self.payee == "publisher" else "affiliate")
        return Listing([Row(str(p.pk), self.name_of(p), [money(self.to_pay(p), p.currency), p.until, p.reference], [badge(Label(p.get_state_display()), TONES.get(p.state, ""))])
                        for p in found[offset:offset + limit]], found.count(), [waits] if waits else [])

    @staticmethod
    def to_pay(payout) -> Decimal:
        return payout.amount

    def paid(self, p) -> dict:
        return facts("", (Label("For what was due on"), p.until), (Label("Made on"), p.created), (Label("Made by"), p.created_by.display_name if p.created_by else ""), (Label("Paid"), p.paid_at),
                     (Label("Marked paid by"), p.paid_by.display_name if p.paid_by else ""), (Label("Reference"), p.reference), (Label("Note"), p.note))



@kind
class PayoutKind(_Payouts):
    kind, area, name = "payout", "money", Label("Payouts to publishers")

    def sheet(self, user, p):
        held = payouts.lines(p)
        who = p.publisher
        return Sheet(f"{who.name}: {p.amount} {p.currency}", "", [badge(Label(p.get_state_display()), TONES.get(p.state, ""))], [
            facts("", (Label("Payout"), p.pk), (Label("Publisher"), opens("publisher", who.slug, who.name)), (Label("Legal name"), who.legal_name), (Label("VAT id"), who.vat_id),
                  (Label("To pay"), money(p.amount, p.currency))),
            _where(who, p.details), self.paid(p),
            table(Label("What it holds"), [Label("Date"), Label("App"), Label("What"), Label("Paid by the buyer"), Label("VAT"), Label("The store's fee"), Label("The publisher's share")],
                  [*((row.at, row.order.app_name, Label(row.get_kind_display()), money(row.signed_amount, p.currency), money(row.signed_vat_amount, p.currency), money(row.signed_store_fee, p.currency),
                      money(row.signed_publisher_share, p.currency)) for row in held["payments"]),
                   ("", Label("Total"), "", money(held["gross"], p.currency), money(held["vat"], p.currency), money(held["fee"], p.currency), money(held["share"], p.currency))]),
            past("payout", str(p.pk))])

    def acts(self, user, p):
        if p is None:
            def make(asked: Asked) -> str:
                return paid_to.said(payouts.build(asked["until"], asked.user), asked["until"], Publisher)
            return [Act("make", Label("Make the payouts"), make, "money.manage", (Field("until", Label("Everything due on"), DAY, required=True, value=payouts.default_until().isoformat()),),
                        Label("For every publisher and currency: the shares of what was sold and is due by this day, less what was given back. No money moves: you pay each and mark it paid."), "main")]
        if p.state != Payout.OPEN:
            return []

        def mark(asked: Asked) -> Label:
            payouts.mark_paid(p, asked.user, asked["reference"], asked["note"])
            return Label("The payout is marked paid.")
        return [Act("paid", Label("Mark as paid"), mark, "money.manage", (REFERENCE, NOTE), Label("After the transfer is made, at the bank or the payment provider. This moves no money."), "main")]


@kind
class AffiliatePayoutKind(_Payouts):
    kind, area, name = "affiliate_payout", ("money", "programmes"), Label("Payouts to affiliates")
    model, payee = AffiliatePayout, "affiliate"

    def on(self):
        return settings.AFFILIATES

    @staticmethod
    def to_pay(payout):
        return payout.gross

    def sheet(self, user, p):
        held, who = affiliates.statement(p), p.affiliate
        rows = [*((line.created, line.order.app_name, self.why(line), money(line.amount, p.currency), money(-line.held, p.currency) if line.held else "", money(line.payable, p.currency)) for line in held["earned"]),
                *((line.created, line.order.app_name, Label("Given back"), money(line.amount, p.currency), money(line.from_holdback, p.currency) if line.from_holdback else "", money(line.payable, p.currency))
                  for line in held["back"]),
                *((row.released_on, row.commission.order.app_name, Label("Held back before, released now"), "", money(row.left, p.currency), money(row.left, p.currency)) for row in held["releases"])]
        document = documents.document(p) if p.document_no else None
        where = words(Label("Where to pay"), "\n".join(filter(None, [f"Skrill, {p.skrill_email}" if p.skrill_email else "", p.details]))) if p.skrill_email or p.details else _where(who, "")
        return Sheet(f"{who.handle}: {p.gross} {p.currency}", "", [badge(Label(p.get_state_display()), TONES.get(p.state, ""))], [
            facts("", (Label("Payout"), p.pk), (Label("Affiliate"), opens("affiliate", who.pk, who.handle)), (Label("Legal name"), who.legal_name), (Label("VAT id"), who.vat_id),
                  (Label("To pay"), money(p.gross, p.currency)), (Label("VAT included"), money(p.document_vat, p.currency) if p.document_vat else ""),
                  (Label("Under the minimum"), Label("The account is being left, or a ban is settled.") if p.regardless else "")),
            where, self.paid(p),
            facts(Label("The document"), (Label("Self-billed credit note"), p.document_no), (Label("Issued on"), p.document_issued), (Label("Recipient"), document["recipient"])) if document else
            notes(Label("The document"), [Label("None: the seller's tax details are not set, or the payout is of nothing.")]),
            table(Label("What it holds"), [Label("Date"), Label("Product"), Label("Earned through"), Label("Commission"), Label("Held back"), Label("In this payout")], rows),
            facts("", (Label("Commissions"), money(held["commissions"], p.currency)), (Label("Held back of them"), money(-held["held"], p.currency)), (Label("Given back"), money(held["taken_back"], p.currency)),
                  (Label("Released from what was held back"), money(held["released"], p.currency)), (Label("The payout"), money(p.amount, p.currency))),
            files(Label("The statement"), [{"name": f"affiliate-payout-{p.pk}.csv", "title": "CSV", "size": "", "path": f"affiliate_payout/{p.pk}/files/csv", "logged": False}]),
            past("affiliate_payout", str(p.pk))])

    @staticmethod
    def why(line):
        if line.basis == "super":
            return Label("An affiliate they brought in")
        return Label("A customer of theirs") if line.basis == "bound_customer" else Label("Their link")

    def file(self, user, p, name, logged):
        if name != "csv":
            return None
        answer = HttpResponse(documents.statement_csv(p, affiliates.statement(p)), content_type="text/csv; charset=utf-8")
        answer["Content-Disposition"] = f'attachment; filename="affiliate-payout-{p.pk}.csv"'
        return answer

    def acts(self, user, p):
        if p is None:
            def make(asked: Asked) -> str:
                return paid_to.said(affiliates.build(asked["until"], asked.user), asked["until"], AffiliateProfile)
            return [Act("make", Label("Make the payouts"), make, "money.manage", (Field("until", Label("Everything due on"), DAY, required=True, value=affiliates.default_until().isoformat()),),
                        Label("For every affiliate and currency: the commissions approved by this day, less what is held back and given back. A balance under the minimum is carried to the next month."), "main")]
        if p.state != AffiliatePayout.OPEN:
            return []

        def mark(asked: Asked) -> Label:
            affiliates.mark_paid(p, asked.user, asked["reference"], asked["note"])
            return Label("The payout is marked paid.")

        def skrill(asked: Asked) -> Label:
            affiliates.pay_through_skrill(p, asked.user)
            return Label("Skrill paid it. The payout is marked paid.")
        acts = [Act("paid", Label("Mark as paid"), mark, "money.manage", (REFERENCE, NOTE), Label("After the transfer is made, at the bank or the payment provider. This moves no money."), "main")]
        if affiliates.can_pay_through_skrill(p):
            acts.insert(0, Act("skrill", Label("Pay through Skrill"), skrill, "money.manage", (),
                               Label("This sends the money from the store's Skrill account now. A second try pays nothing twice."), "danger", again=True))
        return acts


# --------------------------------------------------------------------- tax

def _quarters(today: dt.date) -> list[tuple[int, int]]:
    """This quarter and the eleven before it."""
    year, quarter = tax.quarter_of(today)
    out = []
    for _ in range(12):
        out.append((year, quarter))
        year, quarter = (year, quarter - 1) if quarter > 1 else (year - 1, 4)
    return out


@kind
class TaxKind(Kind):
    """The quarters' figures; the rates stand above them."""

    kind, area, name = "tax", "money", Label("Tax")

    def listing(self, user, state, words_, offset, limit):
        today, quarters = timezone.localdate(), _quarters(timezone.localdate())
        rates: dict[str, list[VatRate]] = {}
        for row in VatRate.objects.order_by("-valid_from"):
            rates.setdefault(row.country, []).append(row)
        rows = []
        for code, name in sorted(tax.EU.items(), key=lambda item: item[1]):
            now = next((r for r in rates.get(code, []) if r.valid_from <= today), None)
            later = "; ".join(f"{r.percent} % {r.valid_from}" for r in reversed(rates.get(code, [])) if r.valid_from > today)
            rows.append((f"{name} {code}", percent(now.percent) if now else Label("None"), now.valid_from if now else "", later, now.note if now else ""))
        problems = tax.problems()
        said = None
        if problems:
            said = notes(Label("To put right") if tax.configured() else Label("No tax is reckoned and no invoice written"), problems, "bad")
        return Listing([Row(f"{year}-{quarter}", f"{year} / {quarter}", [Label("The quarter's figures")]) for year, quarter in quarters[offset:offset + limit]], len(quarters),
                       [block for block in (said, table(Label("VAT rates"), [Label("Country"), Label("Today"), Label("Since"), Label("To come"), Label("Note")], rows)) if block])

    def find(self, pk):
        year, _, quarter = pk.partition("-")
        if not (year.isdecimal() and quarter.isdecimal() and len(pk) == 6 and 2000 <= int(year) <= 2200 and 1 <= int(quarter) <= 4):
            return None
        return int(year), int(quarter)

    def sheet(self, user, subject):
        year, quarter = subject
        report = tax.quarter_report(year, quarter)
        rows = [(f"{r['country_name']} {r['country']}", percent(Decimal(r["percent"])), r["invoices"], money(r["net"], r["currency"]), money(r["vat"], r["currency"]), money(r["gross"], r["currency"])) for r in report["rows"]]
        rows += [(Label("Total"), "", "", money(t["net"], t["currency"]), money(t["vat"], t["currency"]), money(t["gross"], t["currency"])) for t in report["totals"]]
        return Sheet(f"{year} / {quarter}", "", [], [
            facts("", (Label("First day"), report["first"]), (Label("Last day"), report["last"])),
            table(Label("By the buyer's country and the rate"), [Label("Country"), Label("VAT rate"), Label("Documents"), Label("Net amount"), Label("VAT"), Label("Total")], rows, Label("No invoice in this quarter.")),
            notes("", [Label("From the invoices and credit notes written in it, as the one-stop-shop return asks.")]),
            files(Label("The figures"), [{"name": f"vat-{year}-{quarter}.csv", "title": "CSV", "size": "", "path": f"tax/{year}-{quarter}/files/csv", "logged": False}])])

    def file(self, user, subject, name, logged):
        if name != "csv":
            return None
        report, out = tax.quarter_report(*subject), io.StringIO()
        writer = csv.writer(out)
        writer.writerow(["country", "percent", "documents", "net", "vat", "total", "currency"])
        writer.writerows([r["country"], r["percent"], r["invoices"], r["net"], r["vat"], r["gross"], r["currency"]] for r in report["rows"])
        answer = HttpResponse(out.getvalue(), content_type="text/csv; charset=utf-8")
        answer["Content-Disposition"] = f'attachment; filename="vat-{subject[0]}-{subject[1]}.csv"'
        return answer

    def acts(self, user, subject):
        if subject is not None:
            return []

        def rate(asked: Asked) -> Label:
            country = tax.clean_country(asked["country"])
            if not country:
                raise Refused("The country is two letters, such as DE")
            if not 0 <= asked["percent"] < 100 or asked["percent"].as_tuple().exponent < -2:
                raise Refused("The rate is from 0 to under 100, with two places at most")
            row, made = VatRate.objects.update_or_create(country=country, valid_from=asked["valid_from"], defaults={"percent": asked["percent"], "note": asked["note"]})
            audit(asked.user, "tax.rate", "vat_rate", f"{row.country} {row.valid_from}", percent=str(row.percent), new=made)
            return Label("The rate is saved.")
        return [Act("rate", Label("Enter a VAT rate"), rate, "money.manage", (
            Field("country", Label("Country, two letters"), LINE, required=True, most=2), Field("percent", Label("Percent"), AMOUNT, required=True), Field("valid_from", Label("From this day on"), DAY, required=True),
            Field("note", Label("Note"), LINE, most=200)), Label("A rate for a country and a day that is here already is replaced. What was paid before keeps the rate it was paid under."), "main")]
