"""What the store owes a publisher, and paying it.

Every payment carries the publisher's share (split.py). A **payout**
gathers the shares that are due, per publisher and currency:

- a sale or a renewal is due PAYOUT_HOLD_DAYS (30) after it was paid, a sale
  of goods after they were delivered (parcels.py): the time in which it is
  most likely to be given back. Goods that are not marked sent are not due
  at all;
- a refund or a chargeback is due at once, and takes its share off - of goods
  with the sale it takes back, if that is in no payout yet: money that still
  waits is not taken off what other sales brought;
- nothing is paid to a publisher for PAYOUT_DETAILS_HOLD_DAYS (7) after it
  changed where the money goes; make_up() makes that payout afterwards
  (paid_to.py);
- a sum under PAYOUT_MINIMUM, or under nothing, makes no payout: its
  payments stay as they are and count the next time, so a refund after a
  payout comes off the one that follows.

A payment is in one payout and no more. **The portal moves no money.** A
payout says what to pay and where (the publisher's details as they stood);
the operator pays it at the bank or the provider and marks it paid with the
transfer's reference. Paying through the provider's own interface, and the
tax document a payout is to the publisher (a self-billed credit note), are
not built.

Version: 0.27.0 - no payout to payout details that are new; their owner is
                  mailed; the days of goods count from their delivery
Version: 0.9.0
"""

from __future__ import annotations

import datetime as dt
from decimal import Decimal

from django.conf import settings
from django.db import transaction
from django.urls import reverse
from django.utils import timezone

from ..store.models import Publisher, PublisherMember
from ..store.services import audit
from . import paid_to, parcels
from .models import Payment, Payout

ZERO = Decimal("0.00")


class PayoutError(Exception):
    pass


def default_until(today: dt.date | None = None) -> dt.date:
    """The last day of the month before this one."""
    today = today or timezone.localdate()
    return today.replace(day=1) - dt.timedelta(days=1)


def save_details(publisher: Publisher, names: list[str], by) -> Publisher:
    """A publisher's profile as it was changed. Where the money goes is mailed
    to the people who own the publisher - not to its support address, which
    is on the same page - and waits (paid_to.py)."""
    owners = [m.user for m in publisher.members.filter(role=PublisherMember.OWNER).select_related("user")]
    return paid_to.save(publisher, [*names, "updated"], by=by, kind="publisher", target=publisher.slug, people=owners,
                        whose=f"{publisher.name}'s share of its sales", page=settings.BASE_URL + reverse("console:publisher", urlconf=settings.ROOT_URLCONF))


def _sale_of(payment: Payment) -> Payment | None:
    """The payment a refund or a chargeback takes back."""
    paid = [p for p in payment.order.payments.all() if not p.is_reversal]
    return next((p for p in paid if payment.reverses and p.provider_transaction == payment.reverses), paid[-1] if paid else None)


def _is_due(payment: Payment, until: dt.date) -> bool:
    if payment.is_reversal:
        sale = _sale_of(payment) if parcels.is_goods(payment.order) else None
        return sale is None or sale.payout_id is not None or _is_due(sale, until)
    day = parcels.safe_on(payment.order, timezone.localdate(payment.at), settings.PAYOUT_HOLD_DAYS)
    return day is not None and day <= until   # no day: goods that are not marked sent


def _due(until: dt.date, publisher: Publisher | None = None):
    """The payments no payout has taken yet that are due on `until`."""
    found = Payment.objects.filter(payout__isnull=True, at__date__lte=until)
    if publisher is not None:
        found = found.filter(order__app__publisher=publisher)
    for payment in found.select_related("order__app__publisher", "order__delivery").prefetch_related("order__payments").order_by("id"):
        if _is_due(payment, until):
            yield payment


def owed(publisher) -> list[dict]:
    """Per currency: what no payout has taken yet, due or still waiting."""
    rows: dict[str, dict] = {}
    for payment in Payment.objects.filter(payout__isnull=True, order__app__publisher=publisher):
        row = rows.setdefault(payment.currency, {"currency": payment.currency, "amount": ZERO, "payments": 0})
        row["amount"] += payment.signed_publisher_share
        row["payments"] += 1
    return [rows[currency] for currency in sorted(rows)]


@transaction.atomic
def build(until: dt.date | None = None, actor=None, publisher: Publisher | None = None) -> list[Payout]:
    """The payouts for everything due on `until`, or for one publisher's.
    One that has just changed where the money goes waits, for make_up().
    Safe to run again: what a payout took is taken."""
    until = until or default_until()
    if until > timezone.localdate():
        raise PayoutError("A payout cannot be made for days that have not come")
    groups: dict[tuple[int, str], list[Payment]] = {}
    for payment in _due(until, publisher):
        groups.setdefault((payment.order.app.publisher_id, payment.currency), []).append(payment)
    made = []
    for (_, currency), payments in sorted(groups.items()):
        amount = sum((p.signed_publisher_share for p in payments), ZERO)
        if amount < settings.PAYOUT_MINIMUM:
            continue   # carried: these payments count the next time
        payee = payments[0].order.app.publisher
        if payee.payouts_from:
            paid_to.leave_out(payee, until)
            continue
        payout = Payout.objects.create(publisher=payee, currency=currency, until=until, amount=amount,
                                       details=payee.payout_details, created_by=actor if getattr(actor, "pk", None) else None)
        Payment.objects.filter(pk__in=[p.pk for p in payments]).update(payout=payout)
        audit(actor, "payout.made", "payout", str(payout.pk), publisher=payee.slug, amount=str(amount), currency=currency,
              until=until.isoformat(), payments=len(payments))
        made.append(payout)
    return made


def make_up() -> list[Payout]:
    """The payouts build() left out because the details were new, and no
    longer are (a daily timer)."""
    return paid_to.make_up(Publisher, lambda publisher: build(publisher.payout_waits, None, publisher))


@transaction.atomic
def mark_paid(payout: Payout, actor, reference: str, note: str = "") -> Payout:
    payout = Payout.objects.select_for_update().get(pk=payout.pk)
    if payout.state == Payout.PAID:
        raise PayoutError("This payout is marked paid already")
    if not payout.details and payout.publisher.payouts_from:   # it would go to what the profile says now
        raise PayoutError(paid_to.why(payout.publisher))
    reference = (reference or "").strip()
    if not reference:
        raise PayoutError("Give the transfer's reference: it is what proves the payout was paid")
    payout.state = Payout.PAID
    payout.reference = reference[:120]
    payout.note = (note or "").strip()[:300]
    payout.paid_at = timezone.now()
    payout.paid_by = actor if getattr(actor, "pk", None) else None
    payout.save()
    audit(actor, "payout.paid", "payout", str(payout.pk), publisher=payout.publisher.slug, amount=str(payout.amount),
          currency=payout.currency, reference=payout.reference)
    return payout


def lines(payout: Payout) -> dict:
    """A payout as its statement shows it: the payments, and the sums."""
    payments = list(payout.payments.select_related("order__app").order_by("id"))
    return {"payments": payments,
            "gross": sum((p.signed_amount for p in payments), ZERO), "vat": sum((p.signed_vat_amount for p in payments), ZERO),
            "fee": sum((p.signed_store_fee for p in payments), ZERO), "share": sum((p.signed_publisher_share for p in payments), ZERO)}
