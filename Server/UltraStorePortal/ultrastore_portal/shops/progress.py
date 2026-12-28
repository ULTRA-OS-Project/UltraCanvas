"""What a buyer is told of a parcel on its way: a mail at every step - sent,
a tracking link that came or changed, delivered, back and refunded - to the
address the purchase was made with, and the same as news in the UltraStore
app of the account that bought (api/parcels.py).

The steps are the seller's, made on /console/deliveries/ (services.py). The
mail is the store's: it says what the seller marked, and names the seller's
support address for whom it is not true. The tracking link is the seller's
too: https only, and the mail and the page say where it leads.

News are one mark on the delivery and not a list: `news_at`, when something
last happened, and `seen_at`, up to when the buyer's app has shown it.

Version: 0.30.0
"""

from __future__ import annotations

import logging
from urllib.parse import urlsplit

from django.conf import settings
from django.core.exceptions import ValidationError
from django.core.mail import send_mail
from django.core.validators import URLValidator
from django.db import transaction
from django.db.models import Q
from django.template.loader import render_to_string
from django.utils import timezone

from ..billing import services as billing
from .models import Delivery

log = logging.getLogger(__name__)

SHIPPED, TRACKING, DELIVERED, RETURNED = "shipped", "tracking", "delivered", "returned"
SUBJECTS = {SHIPPED: "your {name} is on its way", TRACKING: "follow your {name} on its way",
            DELIVERED: "your {name} was delivered", RETURNED: "your {name} is back and refunded"}
APP_SHOWS = 50   # parcels in the app: the newest


def tracking_link(text: str) -> str:
    """The seller's link, as it is kept: https, a host with a name, and
    nothing that hides where it leads. ValueError says what is wrong."""
    link = text.strip()
    if not link:
        return ""
    if "://" not in link:
        link = "https://" + link
    try:
        URLValidator(schemes=["https"])(link)
        parts = urlsplit(link)
        host = parts.hostname or ""
    except (ValidationError, ValueError):
        raise ValueError("The tracking link is not one: copy the whole address of the carrier's page, starting with https://") from None
    if parts.username is not None or "." not in host or host.replace(".", "").isdigit() or "[" in parts.netloc:
        raise ValueError("The tracking link has to lead to the carrier's page by its name, like https://www.dhl.de/...")
    if len(link) > Delivery._meta.get_field("tracking_url").max_length:
        raise ValueError("The tracking link is too long")
    return link


def happened(delivery: Delivery, what: str) -> None:
    """News for the buyer: marked on the delivery, which the caller saves,
    and mailed once that is written."""
    delivery.news_at = timezone.now()
    transaction.on_commit(lambda: _mail(delivery, what))


def _mail(delivery: Delivery, what: str) -> None:
    """The step is made by now: a mail that cannot go out does not undo it."""
    order = delivery.order
    to = order.payer_email or (order.buyer.email if order.buyer_id else "")
    if not to:
        return
    product = order.app.product
    body = render_to_string("mail/parcel.txt", {
        "what": what, "order": order, "delivery": delivery, "seller": order.app.publisher, "link": billing.order_page_url(order),
        "refunded": billing.money(order.refunded), "returns_days": product.returns_days, "in_app": order.buyer_id is not None})
    try:
        send_mail("UltraStore: " + SUBJECTS[what].format(name=order.app_name), body, None, [to])
    except Exception as error:   # noqa: BLE001 - SMTP fails in many ways
        log.warning("The mail about the parcel of order %s (%s) was not sent: %s", order.public_id, what, error)


# ------------------------------------------------------ for the buyer's app

def parcels_of(user):
    """The parcels of an account: what it bought, and what was bought signed
    out with its address - which the order's page makes the account's too."""
    mine = Q(order__buyer=user) | Q(order__buyer__isnull=True, order__payer_email__iexact=user.email)
    return Delivery.objects.filter(mine, order__paid_at__isnull=False).select_related("order__app__publisher").order_by("-order__paid_at", "-id")


def newest(user) -> list[Delivery]:
    return list(parcels_of(user)[:APP_SHOWS])


def seen(user, until) -> None:
    """The app has shown everything up to `until`: what happened since is
    news still."""
    until = min(until, timezone.now())
    rows = parcels_of(user).filter(Q(seen_at__isnull=True) | Q(seen_at__lt=until)).values_list("pk", flat=True)
    Delivery.objects.filter(pk__in=list(rows)).update(seen_at=until)
