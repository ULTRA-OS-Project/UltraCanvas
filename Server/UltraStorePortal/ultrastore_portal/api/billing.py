"""Buying, as the buyer's store asks for it (Apps/UltraStore/core/
Purchase.cpp; the catalog's payment_url is the store's root):

    POST /v1/checkout {app, code?, language?, promote?}   an order: order_id, secret, amount, currency, checkout_url
                                                     (promote: the token of the advertisement last clicked)
    GET  /v1/orders/<id>?secret=                     its state; when paid the licence, licence_id, receipt_no
    GET  /v1/orders/<id>/receipt?secret=[&no=]       the receipt: a page for a browser, text for anything else
    POST /v1/orders/<id>/download?secret=&file=      {url, expires}: a link to a restricted package, ten minutes
    POST /v1/orders/<id>/subscription/cancel?secret= the buyer ends a subscription
    GET  /v1/licences/<licence id>                   valid, expired or revoked
    GET  /v1/keys                                    the licence key's public half
    POST /v1/stripe/webhook                          Stripe's signed events (JSON) -> OK
    POST /v1/skrill/status, /v1/skrill/recurring     Skrill's signed reports (form fields) -> OK

A provider's address answers as long as that provider's settings are there,
whichever one the store sells through: a subscription goes on where it began.

Version: 0.2.0 - the reports of any provider (billing/providers/): Stripe's
Version: 0.1.0
"""

from __future__ import annotations

import json
import logging

from django.http import HttpResponse
from django.shortcuts import render
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_GET, require_POST

from ..billing import services as billing
from ..billing import providers
from ..billing.models import Invoice, Payment
from ..billing.providers import skrill, stripe
from ..identity import provider
from ..web.utils import too_many
from .views import answer, error

log = logging.getLogger(__name__)


def guarded(view):
    """A BillingError as the JSON error it names."""
    def wrapper(request, *args, **kwargs):
        try:
            return view(request, *args, **kwargs)
        except billing.BillingError as refused:
            return error(refused.status, refused.code, refused.description)
    wrapper.__name__ = view.__name__
    wrapper.__doc__ = view.__doc__
    return wrapper


@csrf_exempt
@require_POST
@guarded
def checkout(request):
    if too_many(request, "checkout", 30, 3600):
        return error(429, "too_many_requests", "Too many orders from this address; try again later")
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        body = None
    if not isinstance(body, dict) or not str(body.get("app") or "").strip():
        return error(400, "bad_request", "The body is a JSON object naming the app")
    # Who is buying, when the client says so with the account's access
    # token: the order is then the account's. Without one it is nobody's,
    # reached by its secret, as before.
    header = request.headers.get("Authorization", "")
    buyer = provider.person_of(header[7:].strip()) if header.lower().startswith("bearer ") else None
    order = billing.create_order(str(body["app"]).strip(), source="store", code=str(body.get("code") or ""), language=str(body.get("language") or ""),
                                 promote=str(body.get("promote") or ""), country=str(body.get("country") or ""), ref=str(body.get("ref") or ""),
                                 via=str(body.get("via") or ""), buyer=buyer)
    return answer({**billing.order_public(order), "secret": order.secret, "checkout_url": billing.checkout_url(order),
                   "environment": billing.environment()})


@require_GET
@guarded
def order(request, public_id: str):
    return answer(billing.order_public(billing.order_by_secret(public_id, request.GET.get("secret"))))


@require_GET
@guarded
def receipt(request, public_id: str):
    found = billing.order_by_secret(public_id, request.GET.get("secret"))
    if not found.paid_at:
        return error(409, "not_paid", "The order is not paid")
    payments = list(found.payments.all())
    number = request.GET.get("no")
    payment = next((p for p in payments if str(p.receipt_no) == number), None) if number else (payments[0] if payments else None)
    if payment is None:
        return error(404, "no_such_receipt", "The order has no receipt with that number")
    context = {"order": found, "payment": payment, "is_reversal": payment.kind in (Payment.REFUND, Payment.CHARGEBACK),
               "invoice": Invoice.objects.filter(payment=payment).first()}
    # With the store's tax details configured the payment has a tax invoice
    # (billing/tax.py), and that is what its receipt is.
    name = "pay/invoice" if context["invoice"] else "pay/receipt"
    if "text/html" in request.headers.get("Accept", ""):
        return render(request, name + ".html", context)
    return render(request, name + ".txt", context, content_type="text/plain; charset=utf-8")


@csrf_exempt
@require_POST
@guarded
def download(request, public_id: str):
    found = billing.order_by_secret(public_id, request.GET.get("secret"))
    return answer(billing.download_url(found, request.GET.get("file", "")))


@csrf_exempt
@require_POST
@guarded
def subscription_cancel(request, public_id: str):
    found = billing.order_by_secret(public_id, request.GET.get("secret"))
    return answer(billing.order_public(billing.cancel_subscription(found)))


@require_GET
@guarded
def licence(request, licence_id: str):
    return answer(billing.licence_status(licence_id))


@require_GET
def keys(request):
    if not billing.selling():
        return error(503, "not_configured", "The store is not set up to sell: " + ", ".join(billing.missing_settings()))
    return answer({"licence_public_key": billing.licence_key().public_hex,
                   "environment": billing.environment()})


def _not_theirs(provider: str):
    return error(404, "not_configured", f"The store has no {providers.get(provider).name} account")


def _skrill(request, *, later: bool):
    if not providers.get("skrill").configured:
        return _not_theirs("skrill")
    try:
        billing.apply(skrill.read({key: str(value) for key, value in request.POST.items()}, later=later))
    except providers.BadSignature:
        return error(403, "bad_signature", "The status report's signature is not the payment provider's")
    except billing.BillingError as refused:
        return error(refused.status, refused.code, refused.description)
    return HttpResponse("OK", content_type="text/plain")


@csrf_exempt
@require_POST
def skrill_status(request):
    """Skrill's report on a payment: an order's, a basket's, a top-up's."""
    return _skrill(request, later=False)


@csrf_exempt
@require_POST
def skrill_recurring(request):
    return _skrill(request, later=True)


@csrf_exempt
@require_POST
def stripe_webhook(request):
    """Stripe's events. Everything of the account comes here, so what is not
    the store's is answered well and left alone; and since Stripe repeats
    for days what was not, only what a repeat can change is refused: a
    question to Stripe that got no answer, an order still being paid."""
    if not providers.get("stripe").configured:
        return _not_theirs("stripe")
    try:
        report = stripe.read(request.body, request.headers.get("Stripe-Signature", ""))
        if report is not None:
            billing.apply(report)
    except providers.BadSignature as wrong:
        return error(400, "bad_signature", str(wrong))
    except providers.ProviderError as refused:
        log.warning("A Stripe event has to come again: %s", refused)
        return error(503, "provider_refused", "Stripe could not be asked about this event")
    except billing.BillingError as refused:
        if refused.status not in (400, 404):
            return error(refused.status, refused.code, refused.description)
        log.warning("A Stripe event is not applied: %s (%s)", refused.description, report.reference or report.payment)
    return HttpResponse("OK", content_type="text/plain")
