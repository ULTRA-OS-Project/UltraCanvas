"""When a sale is safe from being given back: some days after the payment -
of goods after their delivery, as a buyer sends them back only once they are
there. One rule for everybody who is paid out of the sale: the seller's
share waits PAYOUT_HOLD_DAYS (payouts.py), an affiliate's commission
AFFILIATE_APPROVAL_DAYS (affiliates/services.py).

What is known of the parcel is what its seller marks on /console/deliveries/
(shops/services.py). One that is never marked delivered counts as delivered
DELIVERY_ASSUMED_DAYS (30) after it was sent - after the payment, if that was
not marked either: what a seller does not write down keeps nobody's money for
ever. A return the buyer asks for has the same days, from the request, to come
back and be refunded.

Goods are the marketplace's (App.kind "goods"). Of a trade offer the store
knows no delivery: it counts from the payment, like everything that is
downloaded.

Version: 0.25.0
"""

from __future__ import annotations

import datetime as dt

from django.conf import settings
from django.utils import timezone


def is_goods(order) -> bool:
    return order.app.kind == "goods"


def _of(order):
    return getattr(order, "delivery", None)   # shops.models.Delivery; none for an order that came without a basket


def _there_on(order, paid_on: dt.date) -> tuple[dt.date, bool]:
    """The day the goods are there, and whether their seller said so or it
    is assumed."""
    parcel = _of(order)
    if parcel is not None and parcel.delivered_at:
        return timezone.localdate(parcel.delivered_at), True
    sent = timezone.localdate(parcel.shipped_at) if parcel is not None and parcel.shipped_at else paid_on
    return sent + dt.timedelta(days=settings.DELIVERY_ASSUMED_DAYS), False


def safe_on(order, paid_on: dt.date, days: int) -> dt.date:
    """The day a payment of the order, made on `paid_on`, has waited its days."""
    begins = paid_on
    if is_goods(order):
        begins, _ = _there_on(order, paid_on)
        parcel = _of(order)
        if parcel is not None and parcel.return_requested_at:
            begins = max(begins, timezone.localdate(parcel.return_requested_at))
    return begins + dt.timedelta(days=days)


def awaited(order, paid_on: dt.date) -> bool:
    """Goods that are not there yet: neither has their seller said so nor is
    it assumed, and the days have not begun. Not of an order whose money went
    back."""
    if not is_goods(order) or order.revoked_at:
        return False
    there, said = _there_on(order, paid_on)
    return not said and there > timezone.localdate()
