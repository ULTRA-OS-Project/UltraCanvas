"""Stripe: Checkout for the payment, Billing for a subscription, and signed
webhook events for what happened.

**Paying.** The buyer is sent to a Checkout Session, a page of Stripe's the
portal asks for when they come to pay; which ways to pay it offers is set
in Stripe's Dashboard. A one-time purchase is a session in payment mode, a
subscription one in subscription mode with the price and the cycle in it -
no product or price is kept at Stripe. The session names the order twice:
as its client_reference_id, and as `order` in the metadata of the payment
or the subscription it makes.

**What happened** comes as events to /v1/stripe/webhook, signed: the header
Stripe-Signature carries a time and an HMAC-SHA256 of "<time>.<body>" with
the endpoint's secret. An older time than five minutes is refused, so that
a message caught somewhere cannot be sent again. Stripe repeats an event it
got no good answer to, for days, and promises no order between them; so
every report can come twice, and the services take that.

**The id of a payment** is the PaymentIntent's (pi_...) for a one-time
purchase and the invoice's (in_...) for a subscription's payments: that is
what the events of a renewal name. A refund and a dispute know the
PaymentIntent alone; `_intent_of` and `_payment_of` ask Stripe for the
other half.

**Requests** are form-encoded POSTs with the secret key, the answers JSON.
The version of the interface is named in each, so an upgrade at Stripe
changes nothing here; the field names are the ones of that version, read in
Stripe's published types. The transport is a function the tests replace:
nothing here touches the network in a test.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
import hmac
import http.client
import json
import logging
import time
import urllib.error
import urllib.parse
import urllib.request
from decimal import Decimal
from typing import Callable

from django.conf import settings

from .base import BadSignature, HandOff, NotConfigured, Provider, ProviderError, Purchase, Report

log = logging.getLogger(__name__)

API_VERSION = "2026-12-16.endive"
TOLERANCE = 300   # seconds a signed event may be old

# The events the webhook endpoint has to send; `problems` compares.
EVENTS = ("checkout.session.completed", "checkout.session.async_payment_succeeded", "checkout.session.async_payment_failed", "checkout.session.expired",
          "invoice.paid", "invoice.payment_failed", "customer.subscription.deleted",
          "charge.dispute.created", "charge.dispute.closed", "refund.created", "refund.failed")

# Amounts are whole numbers of the currency's smallest unit. ISK and UGX have
# none any more and are still counted in hundredths, so they are not here.
WITHOUT_CENTS = frozenset("BIF CLP DJF GNF JPY KMF KRW MGA PYG RWF VND VUV XAF XOF XPF".split())
THREE_DECIMALS = frozenset("BHD JOD KWD OMR TND".split())

# The languages of the payment page (the session's `locale`).
LOCALES = ("ar", "bg", "cs", "da", "de", "el", "en", "en-GB", "es", "es-419", "et", "fi", "fil", "fr", "fr-CA", "he", "hi-IN", "hr", "hu", "id", "it",
           "ja", "ko", "lt", "lv", "ms", "mt", "nb", "nl", "pl", "pt", "pt-BR", "ro", "ru", "sk", "sl", "sv", "th", "tr", "vi", "zh", "zh-HK", "zh-TW")
_LOCALE = {**{name.split("-")[0].lower(): name for name in reversed(LOCALES)}, **{name.lower(): name for name in LOCALES}, "no": "nb", "nn": "nb"}


# ----------------------------------------------------------------- transport

ApiCall = Callable[[str, str, dict[str, str], bytes | None], tuple[int, str]]   # method, url, headers, body -> status, answer


def http_api_call(method: str, url: str, headers: dict[str, str], body: bytes | None) -> tuple[int, str]:
    request = urllib.request.Request(url, data=body, headers=headers, method=method)
    try:
        with urllib.request.urlopen(request, timeout=30) as answer:   # noqa: S310 - Stripe's own https address
            return answer.status, answer.read().decode("utf-8", "replace")
    except urllib.error.HTTPError as refused:   # a refusal is an answer too: its body says why
        return refused.code, refused.read().decode("utf-8", "replace")


# The transport of the store's own requests to Stripe; the tests put a fake here.
api_call: ApiCall = http_api_call


class StripeRefused(ProviderError):
    """Stripe's refusal, with its code ("resource_missing", ...)."""

    def __init__(self, message: str, status: int = 0, code: str = "") -> None:
        super().__init__(message)
        self.status, self.code = status, code


def request(method: str, path: str, fields: dict[str, str] | None = None, *, once: str = "") -> dict:
    """One request to Stripe and its answer. `once` is the Idempotency-Key:
    the same one again within a day is answered with the first's result."""
    if not settings.STRIPE_SECRET_KEY:
        raise NotConfigured("The Stripe secret key is not configured (ULTRASTORE_PORTAL_STRIPE_SECRET_KEY)")
    url, body = settings.STRIPE_API_URL.rstrip("/") + path, None
    headers = {"Authorization": "Bearer " + settings.STRIPE_SECRET_KEY, "Stripe-Version": API_VERSION}
    encoded = urllib.parse.urlencode(fields or {})
    if method == "POST":
        body, headers["Content-Type"] = encoded.encode(), "application/x-www-form-urlencoded"
        if once:
            headers["Idempotency-Key"] = once[:255]
    elif encoded:
        url += "?" + encoded
    try:
        status, text = api_call(method, url, headers, body)
    except (OSError, http.client.HTTPException) as error:
        raise ProviderError(f"Stripe did not answer: {error}") from error
    try:
        answer = json.loads(text)
    except ValueError:
        answer = None
    if not isinstance(answer, dict):
        raise ProviderError(f"Stripe's answer is not one of its own (HTTP {status})")
    if status >= 400 or "error" in answer:
        error = answer.get("error") if isinstance(answer.get("error"), dict) else {}
        raise StripeRefused(f"Stripe refused: {error.get('message') or error.get('type') or 'HTTP ' + str(status)}", status, error.get("code") or "")
    return answer


# --------------------------------------------------------------------- money

def _unit(currency: str) -> Decimal:
    currency = currency.upper()
    return Decimal(1 if currency in WITHOUT_CENTS else 1000 if currency in THREE_DECIMALS else 100)


def minor(amount: Decimal, currency: str) -> str:
    value = amount * _unit(currency)
    if value != value.to_integral_value():
        raise ProviderError(f"{amount} {currency} is no amount in that currency")
    return str(int(value))


def major(value, currency: str) -> Decimal | None:
    return Decimal(value) / _unit(currency) if isinstance(value, int) else None


# ---------------------------------------------------------------- the events

def signature(body: bytes, secret: str, at: int) -> str:
    return hmac.new(secret.encode(), str(at).encode() + b"." + body, hashlib.sha256).hexdigest()


def verify(body: bytes, header: str, secret: str, *, now: float | None = None) -> None:
    """BadSignature unless the header is Stripe's for this body, and fresh.
    While the secret is being changed Stripe signs with both, so any of the
    signatures may be the one."""
    pairs = [part.strip().partition("=")[::2] for part in (header or "").split(",")]
    times = [value for name, value in pairs if name == "t"]
    if not secret or len(times) != 1 or not times[0].isascii() or not times[0].isdigit() or len(times[0]) > 12:
        raise BadSignature("no signature of Stripe's")
    at = int(times[0])
    expected = signature(body, secret, at)
    if not any(name == "v1" and hmac.compare_digest(expected.encode(), value.encode()) for name, value in pairs):
        raise BadSignature("the signature is not Stripe's")
    if abs((time.time() if now is None else now) - at) > TOLERANCE:
        raise BadSignature("the event is too old")


def _id(value) -> str:
    """The id of an object Stripe names, or gives whole."""
    if isinstance(value, dict):
        value = value.get("id")
    return value if isinstance(value, str) else ""


def _dict(value) -> dict:
    return value if isinstance(value, dict) else {}


def _order(thing: dict) -> str:
    """The store's id in an object's metadata; empty: not one of ours."""
    return _id(_dict(thing.get("metadata")).get("order"))


def _session_report(event: str, session: dict) -> Report | None:
    reference = _order(session)
    if not reference:
        return None
    paid = event == "checkout.session.async_payment_succeeded" or session.get("payment_status") == "paid"
    kind = {"checkout.session.async_payment_failed": Report.FAILED, "checkout.session.expired": Report.CANCELLED}.get(
        event, Report.PAID if paid else Report.PENDING)
    currency = str(session.get("currency") or "").upper()
    return Report(kind, StripeProvider.key, reference=reference, payment=_id(session.get("invoice")) or _id(session.get("payment_intent")),
                  amount=major(session.get("amount_total"), currency), currency=currency, recurring=_id(session.get("subscription")),
                  payer_email=str(_dict(session.get("customer_details")).get("email") or session.get("customer_email") or ""))


def _invoice_report(event: str, invoice: dict) -> Report | None:
    """A subscription's payment. Its first one is reported by the session
    too, under the same id; which comes first is Stripe's to choose."""
    details = _dict(_dict(invoice.get("parent")).get("subscription_details"))
    reference, first = _order(details), invoice.get("billing_reason") == "subscription_create"
    if not reference or not (first or invoice.get("billing_reason") == "subscription_cycle"):
        return None
    paid = event == "invoice.paid"
    currency = str(invoice.get("currency") or "").upper()
    kind = (Report.PAID if paid else Report.FAILED) if first else (Report.RENEWED if paid else Report.RENEWAL_FAILED)
    return Report(kind, StripeProvider.key, reference=reference, payment=_id(invoice.get("id")),
                  amount=major(invoice.get("amount_paid" if paid else "amount_due"), currency), currency=currency,
                  recurring=_id(details.get("subscription")), payer_email=str(invoice.get("customer_email") or ""))


def _payment_of(intent: str) -> str:
    """What the store knows a PaymentIntent by: the invoice it paid, or itself."""
    found = request("GET", "/v1/invoice_payments", {"payment[type]": "payment_intent", "payment[payment_intent]": intent, "limit": "1"})
    rows = found.get("data")
    return (_id(_dict(rows[0]).get("invoice")) if isinstance(rows, list) and rows else "") or intent


def _intent_of(payment: str) -> str:
    """The PaymentIntent to refund for a payment the store knows."""
    if not payment.startswith("in_"):
        return payment
    found = request("GET", "/v1/invoice_payments", {"invoice": payment, "status": "paid", "limit": "10"})
    for row in found.get("data") or []:
        intent = _id(_dict(_dict(row).get("payment")).get("payment_intent"))
        if intent:
            return intent
    raise ProviderError(f"Stripe names no payment of the invoice {payment}")


def _dispute_report(event: str, dispute: dict) -> Report | None:
    """A dispute takes the money at once and gives it back when the store
    wins it: only a lost one is a chargeback. An inquiry (warning_...) has
    taken nothing."""
    status = str(dispute.get("status") or "")
    if status == "lost":
        kind = Report.CHARGEBACK
    elif event == "charge.dispute.created" and not status.startswith("warning_"):
        kind = Report.DISPUTED
    else:
        return None
    intent = _id(dispute.get("payment_intent"))
    if not intent:
        return None
    currency = str(dispute.get("currency") or "").upper()
    return Report(kind, StripeProvider.key, payment=_payment_of(intent), amount=major(dispute.get("amount"), currency), currency=currency,
                  reason=str(dispute.get("reason") or ""))


def _refund_report(event: str, refund: dict) -> Report | None:
    """Money given back - by the portal, which has it already then, or by
    somebody in Stripe's Dashboard."""
    failed = event == "refund.failed" or refund.get("status") in ("failed", "canceled")
    intent = _id(refund.get("payment_intent"))
    if not intent:
        return None
    currency = str(refund.get("currency") or "").upper()
    return Report(Report.REFUND_FAILED if failed else Report.REFUNDED, StripeProvider.key, reference=_order(refund), payment=_payment_of(intent),
                  amount=major(refund.get("amount"), currency), currency=currency, refund=_id(refund.get("id")),
                  reason=str(refund.get("failure_reason" if failed else "reason") or ""))


def read(body: bytes, header: str) -> Report | None:
    """What an event says, once it is Stripe's; None: nothing the store has
    to do with. BadSignature for a message that is not Stripe's, and
    ProviderError when Stripe has to be asked about it and does not answer -
    the event comes again then."""
    verify(body, header, settings.STRIPE_WEBHOOK_SECRET)
    try:
        event = json.loads(body)
    except ValueError as error:
        raise BadSignature("the event is not JSON") from error
    name, thing = str(_dict(event).get("type") or ""), _dict(_dict(_dict(event).get("data")).get("object"))
    if name not in EVENTS:
        return None
    if name.startswith("checkout.session."):
        return _session_report(name, thing)
    if name.startswith("invoice."):
        return _invoice_report(name, thing)
    if name == "customer.subscription.deleted":
        reference = _order(thing)
        return Report(Report.ENDED, StripeProvider.key, reference=reference, recurring=_id(thing.get("id")),
                      reason=str(_dict(thing.get("cancellation_details")).get("reason") or "")) if reference else None
    if name.startswith("charge.dispute."):
        return _dispute_report(name, thing)
    return _refund_report(name, thing)


# -------------------------------------------------------------- the provider

class StripeProvider(Provider):
    key = "stripe"
    name = "Stripe"
    takes = "Stripe takes cards and the ways to pay of your country."
    needs = ("STRIPE_SECRET_KEY", "STRIPE_WEBHOOK_SECRET")

    @property
    def sandbox(self) -> bool:
        return "_test_" in settings.STRIPE_SECRET_KEY[:8]

    def hand_off(self, purchase: Purchase) -> HandOff:
        price, made = "line_items[0][price_data]", "subscription_data" if purchase.cycle else "payment_intent_data"
        fields = {
            "mode": "subscription" if purchase.cycle else "payment",
            "client_reference_id": purchase.reference,
            "metadata[order]": purchase.reference,
            f"{made}[metadata][order]": purchase.reference,
            f"{made}[description]": purchase.name[:250],
            "line_items[0][quantity]": "1",
            f"{price}[currency]": purchase.currency.lower(),
            f"{price}[unit_amount]": minor(purchase.amount, purchase.currency),
            f"{price}[product_data][name]": purchase.name[:250],
            f"{price}[product_data][description]": purchase.detail[:500],
            # What is charged is what the order and its invoice say, in their currency.
            "adaptive_pricing[enabled]": "false",
            "success_url": purchase.return_url,
            "cancel_url": purchase.cancel_url,
            "locale": _LOCALE.get(purchase.language.replace("_", "-").lower()) or _LOCALE.get(purchase.language[:2].lower(), "auto"),
        }
        if purchase.cycle:
            if purchase.renewal is not None and purchase.renewal != purchase.amount:
                raise ProviderError("A subscription whose first payment differs from the later ones is not built for Stripe")
            fields[f"{price}[recurring][interval]"] = purchase.cycle
        if purchase.email:
            fields["customer_email"] = purchase.email
        # The same purchase asked for again on the same day is the same page,
        # so two tabs are one payment; after a failed one it is a new page.
        content = hashlib.sha256(urllib.parse.urlencode(fields).encode()).hexdigest()[:16]
        day = dt.datetime.now(dt.timezone.utc).strftime("%Y%m%d")
        session = request("POST", "/v1/checkout/sessions", fields, once=f"pay-{purchase.reference}-{day}-{content}-{purchase.tried}")
        url = str(session.get("url") or "")
        if not url.startswith("https://"):
            raise ProviderError("Stripe gave no address for the payment")
        return HandOff(url)

    def refund(self, payment: str, *, amount: Decimal, currency: str, whole: bool, reference: str, note: str = "", once: str = "") -> str:
        fields = {"payment_intent": _intent_of(payment), "amount": minor(amount, currency), "metadata[order]": reference}
        if note:
            fields["metadata[note]"] = note[:500]
        done = request("POST", "/v1/refunds", fields, once=f"refund-{once}" if once else "")
        if done.get("status") in ("failed", "canceled"):
            raise ProviderError(f"Stripe did not make the refund ({done.get('failure_reason') or done.get('status')})")
        return _id(done.get("id"))

    def end_recurring(self, recurring: str) -> None:
        """Asked first: a subscription that has ended is no error, one this
        account does not know is - it goes on being charged somewhere."""
        path = "/v1/subscriptions/" + urllib.parse.quote(recurring, safe="")
        if request("GET", path).get("status") in ("canceled", "incomplete_expired"):
            return
        ended = request("DELETE", path)
        if ended.get("status") != "canceled":
            raise ProviderError(f"Stripe did not end the subscription (it is {ended.get('status') or '?'})")

    def problems(self) -> list[str]:
        """The webhook endpoint: there, switched on, and sent every event the
        store lives by - a renewal nobody reports is a licence that ends
        although it is paid."""
        address = settings.BASE_URL + "/v1/stripe/webhook"
        rows = [row for row in request("GET", "/v1/webhook_endpoints", {"limit": "100"}).get("data") or [] if _dict(row).get("url") == address]
        on = [row for row in rows if row.get("status") == "enabled"]
        if not on:
            return [f"the webhook endpoint {address} is {'switched off' if rows else 'not there'}"]
        sent = {name for row in on for name in row.get("enabled_events") or []}
        left = [] if "*" in sent else [name for name in EVENTS if name not in sent]
        return [f"the webhook endpoint does not send {', '.join(left)}"] if left else []
