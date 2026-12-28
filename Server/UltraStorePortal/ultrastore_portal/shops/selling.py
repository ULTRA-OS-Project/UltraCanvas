"""What a seller is told of the goods they sold: a mail for each basket, as
soon as it is paid, and a reminder when a parcel is not marked sent - the
buyer waits for it, and nobody is paid for it before (billing/parcels.py).

Both go to the address the publisher gives for support and to those who can
mark a parcel, the owner and the developers. The buyer's address is not in
them: it stands on /console/deliveries/, which also says when the money went
back and nothing is to be sent any more.

The reminder comes with the daily maintenance (`ultrastore-portal shops
remind`), `SHIP_REMINDER_DAYS` after the payment - later where the product
promises a longer delivery - and every week after that. It is one mail for
all the parcels that wait.

Version: 0.28.0
"""

from __future__ import annotations

import datetime as dt
import logging
from itertools import groupby

from django.conf import settings
from django.core.mail import send_mail
from django.template.loader import render_to_string
from django.utils import timezone

from ..billing.models import Order
from ..store.models import Publisher, PublisherMember
from .models import Delivery

log = logging.getLogger(__name__)

AGAIN = 7   # days from one reminder to the next


def _tell(publisher: Publisher, subject: str, template: str, **said) -> bool:
    """A mail that cannot go out undoes nothing; whether it went."""
    people = {member.user.email for member in publisher.members.filter(role__in=PublisherMember.APPS).select_related("user")}
    to = sorted(address for address in people | {publisher.support_email} if address)
    if not to:
        return False
    body = render_to_string(template, {**said, "seller": publisher, "page": f"{settings.BASE_URL}/console/deliveries/"})
    try:
        send_mail("UltraStore: " + subject, body, None, to)
    except Exception as error:   # noqa: BLE001 - SMTP fails in many ways
        log.warning("The mail to %s (%s) was not sent: %s", publisher.slug, subject, error)
        return False
    return True


def sold(order: Order) -> None:
    """A basket's goods of one seller are one mail: the first of its orders
    speaks for all of them."""
    orders = [order]
    if order.checkout_id:
        orders = list(Order.objects.filter(checkout=order.checkout_id, provider_transaction=order.provider_transaction, app__publisher=order.app.publisher_id,
                                           app__kind="goods", paid_at__isnull=False).select_related("app__product", "delivery").order_by("pk"))
        if orders and orders[0].pk != order.pk:
            return
    subject = f"you sold {order.quantity} x {order.app_name}" if len(orders) == 1 else f"you sold {len(orders)} articles in one order"
    _tell(order.app.publisher, subject, "mail/sold.txt", orders=orders, no_address=not orders[0].delivery.address,
          days=min(o.app.product.delivery_days for o in orders))


def _late(today: dt.date) -> list[Delivery]:
    """The parcels that should be on their way by now, a publisher's
    together. Not those whose money went back, nor the ones that were paid
    out before "sent" was asked for: there is nothing to win by marking them."""
    rows = (Delivery.objects.filter(state="preparing", order__paid_at__isnull=False, order__revoked_at__isnull=True,
                                    order__app__publisher__state=Publisher.APPROVED)
            .exclude(order__payments__payout__isnull=False).select_related("order__app__publisher", "order__app__product")
            .order_by("order__app__publisher", "order__paid_at", "pk"))
    late = []
    for row in rows:
        row.waited = (today - timezone.localdate(row.order.paid_at)).days
        if row.waited >= max(settings.SHIP_REMINDER_DAYS, row.order.app.product.delivery_days):
            late.append(row)
    return late


def remind(today: dt.date | None = None) -> int:
    """How many sellers were reminded. One who was, is again after a week -
    or when another parcel is late: the mail then names all of them."""
    if not settings.SHIP_REMINDER_DAYS:
        return 0
    today, told = today or timezone.localdate(), 0
    for publisher, rows in groupby(_late(today), key=lambda row: row.order.app.publisher):
        parcels = list(rows)
        if all(row.reminded_at and (today - timezone.localdate(row.reminded_at)).days < AGAIN for row in parcels):
            continue
        subject = "a parcel waits to be sent" if len(parcels) == 1 else f"{len(parcels)} parcels wait to be sent"
        if _tell(publisher, subject, "mail/unsent.txt", parcels=parcels, again=AGAIN):   # else tomorrow
            Delivery.objects.filter(pk__in=[row.pk for row in parcels]).update(reminded_at=timezone.now())
            told += 1
    return told
