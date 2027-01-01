"""Money given back by the team: who may give how much, and who is asked
above that (the operator's order page and /v1/support/, api/support.py).

- **Up to a limit an operator decides alone.** `orders.refund` opens refunds
  up to SUPPORT_REFUND_LIMIT euros an *order* - everything given back on it
  counts, so that two refunds are no way around. An order in another
  currency has no limit to stay under: it is asked for.
- **Above it somebody else decides.** What was asked for waits as a
  RefundRequest until an operator with `money.manage` makes or declines it,
  and it is made with the amount that was asked for, never with another one.
  Nobody decides on their own request.
- **`money.manage` has no limit.**

The limit is looked at here, under the lock on the order, and nowhere else:
what an application or a page shows of it is only a courtesy.
"""

from __future__ import annotations

from decimal import Decimal

from django.conf import settings
from django.db import transaction
from django.utils import timezone

from ..store.services import audit
from . import services
from ..accounts.addresses import same
from .models import Order, RefundRequest
from .services import BillingError, money

ASK, MANAGE = "orders.refund", "money.manage"


def _may(actor, *permissions: str) -> None:
    if not any(actor.may(permission) for permission in permissions):
        raise BillingError(403, "forbidden", f"The role {actor.role} does not decide on money")


def limit_of(actor, order: Order) -> Decimal | None:
    """What this operator may still give back on this order alone; None: no limit."""
    if actor.may(MANAGE):
        return None
    if not actor.may(ASK) or order.currency != "EUR" or order.buyer_id == actor.pk or same(order.payer_email, actor.email):   # one's own purchase: a colleague looks at it
        return Decimal("0.00")
    return max(Decimal("0.00"), settings.SUPPORT_REFUND_LIMIT - order.refunded)


def _value(order: Order, amount: str) -> Decimal:
    """What is asked for: `amount`, or what is left of the latest payment.
    The rules of a refund are services.refund's; here only what it takes to
    hold it against the limit."""
    _, left = services.refundable(order)
    value = services.parse_money(amount) if amount else left
    if value is None or value <= 0 or value != value.quantize(Decimal("0.01")):
        raise BillingError(400, "bad_amount", "The amount is not a number above zero")
    if value > left:
        raise BillingError(400, "bad_amount", f"The latest payment has {money(left)} {order.currency} left to refund")
    return value


@transaction.atomic
def refund(order: Order, actor, *, amount: str = "", revoke: bool | None = None, note: str = "", once: str = "", conversation: int | None = None) -> RefundRequest | None:
    """The money goes back now (None), or the refund is above what this
    operator gives back alone: then it is asked for, and the request is the
    answer."""
    _may(actor, ASK, MANAGE)
    order = Order.objects.select_for_update().select_related("app").get(pk=order.pk)
    note = " ".join(note.split())[:300]
    if not order.paid_at:
        raise BillingError(409, "not_paid", "The order is not paid")
    if services.refund_made(order, once, amount):   # the answer was lost: less is left by now, and the limit too
        return None
    value, limit = _value(order, amount), limit_of(actor, order)
    if limit is None or value <= limit:
        services.refund(order, actor, amount=money(value), revoke=revoke, note=note, once=once)
        return None
    if not note:
        raise BillingError(400, "bad_request", "This is above what you give back alone. Say why: whoever decides reads it")
    if RefundRequest.objects.filter(order=order, decided_at__isnull=True).exists():
        raise BillingError(409, "asked_already", "A refund of this order is asked for already and waits for a decision")
    row = RefundRequest.objects.create(order=order, amount=value, currency=order.currency, revoke=revoke, note=note, asked_by=actor, conversation=conversation)
    audit(actor, "order.refund_asked", "order", order.public_id, app=order.app.app_id, amount=money(value), note=note)
    return row


def waiting():
    """What waits for a decision, the longest waiting first."""
    return RefundRequest.objects.filter(decided_at__isnull=True).select_related("order", "asked_by").order_by("asked_at", "id")


def open_of(order: Order) -> RefundRequest | None:
    return waiting().filter(order=order).first()


@transaction.atomic
def decide(pk: int, actor, *, make: bool, answer: str = "") -> RefundRequest:
    """The refund is made as it was asked for, or declined with a reason."""
    _may(actor, MANAGE)
    row = RefundRequest.objects.select_for_update().select_related("order").filter(pk=pk).first()
    answer = " ".join(answer.split())[:300]
    if row is None:
        raise BillingError(404, "no_such_request", "There is no such request")
    if row.decided_at is not None:
        raise BillingError(409, "decided_already", "This was decided already")
    if row.asked_by_id == actor.pk:
        raise BillingError(403, "your_own", "You asked for this refund: somebody else decides on it")
    if not make and not answer:
        raise BillingError(400, "bad_request", "Say why not: whoever asked reads it")
    if make:
        services.refund(row.order, actor, amount=money(row.amount), revoke=row.revoke, note=row.note, once=f"request-{row.pk}")
    row.state, row.decided_by, row.decided_at, row.answer = RefundRequest.MADE if make else RefundRequest.DECLINED, actor, timezone.now(), answer
    row.save(update_fields=["state", "decided_by", "decided_at", "answer"])
    audit(actor, "order.refund_approved" if make else "order.refund_declined", "order", row.order.public_id, amount=money(row.amount), note=answer)
    _tell(row, actor)
    return row


@transaction.atomic
def withdraw(pk: int, actor) -> RefundRequest:
    """Whoever asked does not want it any more."""
    row = RefundRequest.objects.select_for_update().select_related("order").filter(pk=pk, decided_at__isnull=True).first()
    if row is None or row.asked_by_id != actor.pk:
        raise BillingError(404, "no_such_request", "You have no such request that still waits")
    row.state, row.decided_by, row.decided_at = RefundRequest.WITHDRAWN, actor, timezone.now()
    row.save(update_fields=["state", "decided_by", "decided_at"])
    audit(actor, "order.refund_withdrawn", "order", row.order.public_id, amount=money(row.amount))
    return row


def _tell(row: RefundRequest, actor) -> None:
    """In the conversation it came from, for whoever asked: a note of the team's."""
    from ..feedback import services as feedback
    from ..feedback.models import Entry, Item

    item = Item.objects.filter(pk=row.conversation).first() if row.conversation else None
    if item is None:
        return
    done = "is made" if row.state == RefundRequest.MADE else "is declined"
    feedback.add_entry(item, kind=Entry.NOTE, author_name=actor.shown_to_people or "The team", staff=True, operator=str(actor.pk),
                       body=f"The refund of {money(row.amount)} {row.currency} {done}." + (f" {row.answer}" if row.answer else ""))
