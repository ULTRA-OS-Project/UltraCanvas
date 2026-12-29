"""The parcels of what an account bought, as the UltraStore app shows them
(shops/progress.py): how far each got, and which has news.

    GET  /v1/parcels        {as_of, unread, parcels: [...]}: the 50 newest
    POST /v1/parcels/seen   {as_of} -> {as_of, unread}: everything up to the `as_of` of an
                            answer was shown; what happened since stays news

Both with `Authorization: Bearer <access token>` of a sign-in that was granted
the scope `purchases`: what a person buys is not every application's to read.
A parcel is

    {id, name, quantity, seller, state, carrier, tracking, tracking_url, paid_on, shipped_on,
     delivered_on, return_requested_on, returned_on, news_at, unread, url}

`state` is preparing, shipped, delivered or returned, or cancelled when the
money went back before the parcel was sent. A day is "YYYY-MM-DD" or "",
`url` the page of the purchase in the browser. The application writes its own
sentences from these, in the person's language.

Errors are {"error", "error_description"}: `invalid_token` (401),
`insufficient_scope` (403: sign in once more), `bad_request` (400).

Version: 0.30.0
"""

from __future__ import annotations

from django.utils import timezone
from django.utils.dateparse import parse_datetime
from django.views.decorators.cache import never_cache

from ..billing import services as billing
from ..identity import provider
from ..shops import progress
from .feedback import Refused, bearer, body_of, person, route

SCOPE = "purchases"


def buyer(request):
    """Who the token speaks for, when its sign-in may see the purchases."""
    user = person(request)
    if provider.person_with_scope(bearer(request), SCOPE) is None:
        raise Refused(403, "insufficient_scope", f"This sign-in was not granted the purchases (scope {SCOPE}): sign in again")
    return user


def _day(at) -> str:
    return timezone.localdate(at).isoformat() if at else ""


def _parcel(delivery) -> dict:
    order = delivery.order
    return {"id": delivery.pk, "name": order.app_name, "quantity": order.quantity, "seller": order.app.publisher.name,
            "state": "cancelled" if delivery.cancelled else delivery.state,
            "carrier": delivery.carrier, "tracking": delivery.tracking, "tracking_url": delivery.tracking_url,
            "paid_on": _day(order.paid_at), "shipped_on": _day(delivery.shipped_at), "delivered_on": _day(delivery.delivered_at),
            "return_requested_on": _day(delivery.return_requested_at), "returned_on": _day(delivery.returned_at),
            "news_at": delivery.news_at.isoformat() if delivery.news_at else "", "unread": delivery.has_news, "url": billing.order_page_url(order)}


def mine(request):
    now = timezone.now()
    found = progress.newest(buyer(request))
    return {"as_of": now.isoformat(), "unread": sum(1 for d in found if d.has_news), "parcels": [_parcel(d) for d in found]}


def seen(request):
    user = buyer(request)
    try:
        until = parse_datetime(str(body_of(request).get("as_of") or ""))
    except ValueError:
        until = None
    if until is None or timezone.is_naive(until):
        raise Refused(400, "bad_request", "The body is a JSON object with the as_of of the answer that was shown")
    progress.seen(user, until)
    return {"as_of": timezone.now().isoformat(), "unread": sum(1 for d in progress.newest(user) if d.has_news)}


parcels = never_cache(route(GET=mine))
parcels_seen = never_cache(route(POST=seen))
