"""When a sale is safe from being given back: some days after the payment -
of goods after their delivery, as a buyer sends them back only once they are
there. One rule for everybody who is paid out of the sale: the seller's
share waits PAYOUT_HOLD_DAYS (payouts.py), an affiliate's commission
AFFILIATE_APPROVAL_DAYS (affiliates/services.py).

What is known of the parcel is what its seller marks on /console/deliveries/
(shops/services.py):

- **one that is not marked sent earns nobody anything yet**: the days do not
  begin, however long ago it was paid. Nobody is paid for what was never sent;
- one that was sent and never marked delivered counts as delivered
  DELIVERY_ASSUMED_DAYS (30) after it was sent: there the money does not wait
  for ever;
- a return the buyer asks for has the same days, from the request, to come
  back and be refunded.

Goods whose whole price went back before they were sent wait for nothing: the
sale and what took it back are reckoned together from that day, and come to
nothing.

Goods are the marketplace's (App.kind "goods"). Of a trade offer the store
knows no delivery: it counts from the payment, like everything that is
downloaded.

Version: 0.25.0
"""

from __future__ import annotations

import datetime as dt

from django.conf import settings
from django.utils import timezone

SENDING, DELIVERY = "sending", "delivery"   # what goods wait for (waits_for)


def is_goods(order) -> bool:
    return order.app.kind == "goods"


def _of(order):
    return getattr(order, "delivery", None)   # shops.models.Delivery


def _there_on(parcel) -> dt.date | None:
    """The day the goods are there: as their seller said, or as it is
    assumed. None while they are not sent."""
    if parcel is None:
        return None
    if parcel.delivered_at:
        return timezone.localdate(parcel.delivered_at)
    if parcel.shipped_at:
        return timezone.localdate(parcel.shipped_at) + dt.timedelta(days=settings.DELIVERY_ASSUMED_DAYS)
    return None


def _all_back_on(order) -> dt.date | None:
    """The day the last of the order's price went back, if all of it did."""
    back = [p for p in order.payments.all() if p.is_reversal]
    if not back or sum(p.amount for p in back) < order.amount:
        return None
    return timezone.localdate(max(p.at for p in back))


def safe_on(order, paid_on: dt.date, days: int) -> dt.date | None:
    """The day a payment of the order, made on `paid_on`, has waited its
    days. None: goods that are not marked sent, whose days have not begun."""
    wait = dt.timedelta(days=days)
    if not is_goods(order):
        return paid_on + wait
    parcel = _of(order)
    there = _there_on(parcel)
    if there is None:
        return _all_back_on(order)
    if parcel.return_requested_at:
        there = max(there, timezone.localdate(parcel.return_requested_at))
    return there + wait


def waits_for(order) -> str:
    """What the days of the order have not begun for: SENDING, DELIVERY, or
    "" when they have, when it is no goods, or when its money went back."""
    if not is_goods(order) or order.revoked_at:
        return ""
    parcel = _of(order)
    there = _there_on(parcel)
    if there is None:
        return SENDING
    return DELIVERY if not parcel.delivered_at and there > timezone.localdate() else ""
