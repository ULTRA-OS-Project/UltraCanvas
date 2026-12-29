"""What an account bought, as the UltraStore application asks for it
(Apps/UltraStore/core/Purchases.cpp): the list a person sees on their
account's page, and the licences that follow them to another machine.

    GET  /v1/purchases[?before=]  {purchases: [...], next}: the paid orders, the newest first, 100 at a
                                  time; `next` is the `before` of the page after this one, "" on the last
    POST /v1/purchases            {order_id, secret} -> {purchase}: an order that is nobody's yet - bought
                                  signed out - becomes the account's

Both with `Authorization: Bearer <access token>` of a sign-in that was granted
the scope `purchases`, as the parcels (parcels.py). A purchase is

    {order_id, secret, app, name, kind, seller, quantity, amount, currency, status, paid_on, receipt_no,
     licence_id, licence, cycle, paid_until, valid_until, subscription_status, revoked, revoked_reason, url}

`status` is the order's (paid, refunded, chargeback), `licence` the signed
licence while the order is paid and "" once it was taken back. The secret is
the order's own: with it the machine asks for the order again (a renewal, a
refund), downloads a paid app's packages and ends a subscription, as the
machine that bought it does (billing.py). So the answer is never cached.

An account's purchases are the orders it made and, as with the parcels, those
made signed out with its own verified address. Handing in an order's secret
is for the others, bought under another address or none: it proves that the
machine holds the purchase. An order that is another account's stays there.

Errors are {"error", "error_description"}: `invalid_token` (401),
`insufficient_scope` (403: sign in once more), `bad_request` (400),
`no_such_order` (404), `not_paid`, `taken` (409).

Version: 0.31.0
"""

from __future__ import annotations

from django.db.models import Q
from django.views.decorators.cache import never_cache

from ..billing import services as billing
from ..billing.models import Order
from ..store.services import audit
from .feedback import Refused, body_of, route
from .parcels import buyer

PAGE = 100


def _day(day) -> str:
    return day.isoformat() if day else ""


def _purchase(order: Order) -> dict:
    return {"order_id": order.public_id, "secret": order.secret, "app": order.app.app_id, "name": order.app_name, "kind": order.app.kind,
            "seller": order.app.publisher.name, "quantity": order.quantity, "amount": billing.money(order.amount), "currency": order.currency,
            "status": order.status, "paid_on": order.paid_at.strftime("%Y-%m-%d"), "receipt_no": order.receipt_no or 0,
            "licence_id": order.licence_id, "licence": order.licence if order.is_paid and not order.revoked else "", "cycle": order.cycle,
            "paid_until": _day(order.paid_until), "valid_until": _day(order.valid_until), "subscription_status": order.subscription_status,
            "revoked": order.revoked, "revoked_reason": order.revoked_reason, "url": billing.order_page_url(order)}


def bought_by(user):
    return Order.objects.filter(Q(buyer=user) | Q(buyer__isnull=True, payer_email__iexact=user.email), paid_at__isnull=False) \
        .select_related("app__publisher").order_by("-pk")


def mine(request):
    rows = bought_by(buyer(request))
    before = request.GET.get("before", "")
    if before:
        last = rows.filter(public_id=before).values_list("pk", flat=True).first()
        if last is None:
            raise Refused(400, "bad_request", "before is the next of the page read last")
        rows = rows.filter(pk__lt=last)
    found = list(rows[:PAGE + 1])
    page = found[:PAGE]
    return {"purchases": [_purchase(order) for order in page], "next": page[-1].public_id if len(found) > PAGE else ""}


def claim(request):
    user, body = buyer(request), body_of(request)
    try:
        order = billing.order_by_secret(str(body.get("order_id") or ""), str(body.get("secret") or ""))
    except billing.BillingError as refused:
        raise Refused(refused.status, refused.code, refused.description) from None
    if not order.paid_at:
        raise Refused(409, "not_paid", "The order is not paid")
    # One statement, so two accounts asking at once do not both get it.
    if Order.objects.filter(pk=order.pk, buyer__isnull=True).update(buyer=user):
        audit(user, "order.claim", "order", order.public_id, app=order.app.app_id)
    elif not Order.objects.filter(pk=order.pk, buyer=user).exists():
        raise Refused(409, "taken", "This purchase is on another account")
    return {"purchase": _purchase(order)}


purchases = never_cache(route(GET=mine, POST=claim))
