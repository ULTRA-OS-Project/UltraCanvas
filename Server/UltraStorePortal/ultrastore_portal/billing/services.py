"""Buying: an order opened, the payment provider's report believed or not,
the licence issued, a subscription renewed, money given back, and the
download link signed for a buyer.

The rules are the ones the native store was written against
(Docs/UltraStore/README.md, *Payment*; Apps/UltraStore/core/Purchase.h):

- An order is priced from the listing when it is opened. Its id names it
  to the provider; its secret is the buyer's.
- **Only the provider's signed, server-to-server report pays an order.**
  The browser coming back proves nothing. The report's signature, amount
  and currency are checked against the order; a repeat changes nothing.
- A paid order has a licence (licence.py), a receipt number, and for a
  subscription a paid period; each renewal the provider reports starts the
  next period and re-issues the licence under the same id.
- A refund is the operator's, through the provider; a chargeback is the
  provider's report. Either takes the licence back when everything paid is
  reversed - of a subscription, when the running period's payment is - or
  when the operator says so.
- **Where the licence is taken back, the recurring payment ends** with the
  provider that holds it. One the provider does not end at once stays due
  (Order.recurring_end_due) and is asked for again every day (end_due).
- Money the provider took and the store owes nothing for - a purchase paid
  twice, a renewal after the licence was taken back - is given back at once.
- A paid app's packages without a trial are in the publish folder's
  restricted/; a buyer gets a link to one that the web server accepts for
  ten minutes (nginx secure_link_md5).

Who the provider is, this module does not know: it asks and is told
through providers/ - Stripe, Skrill, and "test", which a developer's
machine and the tests use. What one tells arrives as a Report, whose
signature the provider's module has checked, and `apply` does the rest.
"""

from __future__ import annotations

import base64
import calendar
import datetime as dt
import hashlib
import hmac
import logging
import secrets
import time
from decimal import Decimal, InvalidOperation

from django.conf import settings
from django.core.mail import send_mail
from django.db import transaction
from django.db.models import Q
from django.template.loader import render_to_string
from django.utils import timezone

from ..store import constants
from ..store.models import App, Package, Release, Setting
from ..store.services import audit
from . import providers, split, tax
from .licence import LicenceKey
from .models import Order, Payment
from .providers import Provider, ProviderError, Purchase, Report, dummy

log = logging.getLogger(__name__)

CYCLES = {"monthly": "month", "yearly": "year"}   # the listing's pricing model -> the billing cycle


class BillingError(Exception):
    """A request the purchase's state does not allow: the HTTP status, the
    error code and the sentence for the person."""

    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


# ------------------------------------------------------------------ settings

def missing_settings() -> list[str]:
    """What keeps the store from selling; empty when it can."""
    provider = providers.current()
    if provider is None:
        return ["ULTRASTORE_PORTAL_PAYMENT_PROVIDER"]
    missing = provider.missing()
    if not settings.RESTRICTED_SECRET:
        missing.append("ULTRASTORE_PORTAL_RESTRICTED_SECRET")
    return missing


def selling() -> bool:
    return not missing_settings()


def environment() -> str:
    """"sandbox" while what the store takes is no real money."""
    provider = providers.current()
    return "sandbox" if provider is not None and provider.sandbox else "production"


def provider_of(order: Order) -> Provider:
    """The provider the order was paid through."""
    provider = providers.get(order.provider)
    if provider is None:
        raise BillingError(503, "not_configured", f"The order was paid through {order.provider or 'no provider'}, which the store does not work with")
    return provider


def _refused(error: ProviderError) -> BillingError:
    if isinstance(error, providers.NotConfigured):
        return BillingError(503, "not_configured", str(error))
    return BillingError(502, "provider_refused", str(error))


def licence_key() -> LicenceKey:
    """The store's licence key: the configured seed, else the one kept in
    the database, made on the first call."""
    if settings.LICENCE_SEED:
        return LicenceKey(bytes.fromhex(settings.LICENCE_SEED))
    row = Setting.objects.filter(key="licence_seed").first()
    if row and row.value:
        return LicenceKey(bytes.fromhex(row.value))
    key = LicenceKey.generate()
    row, created = Setting.objects.get_or_create(key="licence_seed", defaults={"value": key.seed_hex})
    return key if created else LicenceKey(bytes.fromhex(row.value))


# --------------------------------------------------------------------- money

def bought_by(user):
    """What an account bought: the orders it made, and those made signed out
    with its own proven address."""
    return Order.objects.filter(Q(buyer=user) | Q(pk__in=paid_under(user.email, buyer__isnull=True)), paid_at__isnull=False) \
        .select_related("app__publisher").order_by("-pk")


def paid_under(email: str, **which) -> list[int]:
    """The orders paid for under exactly this address: what the database
    takes for the same is not always it (accounts/addresses.py)."""
    from ..accounts import addresses

    found = Order.objects.filter(payer_email__iexact=email, paid_at__isnull=False, **which).order_by("-paid_at").values_list("pk", "payer_email") if email else []
    return [pk for pk, payer in found if addresses.same(payer, email)]


def money(value) -> str:
    return f"{Decimal(value):.2f}"


def parse_money(text: str) -> Decimal | None:
    try:
        value = Decimal(str(text).strip())
    except (InvalidOperation, ValueError):
        return None
    return value if value.is_finite() and abs(value) < 10 ** 7 else None   # more than an order can hold is a mistake


def next_receipt_no() -> int:
    """The next receipt number: one counter for the store, counted under a
    lock so two payments at once never share one. Call inside a
    transaction."""
    Setting.objects.get_or_create(key="receipt_no", defaults={"value": "0"})
    row = Setting.objects.select_for_update().get(key="receipt_no")
    number = int(row.value or "0") + 1
    row.value = str(number)
    row.save(update_fields=["value"])
    return number


def add_cycle(day: dt.date, cycle: str) -> dt.date:
    """The same day one month or one year on; the last day of a shorter month."""
    if cycle == "year":
        year, month = day.year + 1, day.month
    else:
        year, month = (day.year + 1, 1) if day.month == 12 else (day.year, day.month + 1)
    return dt.date(year, month, min(day.day, calendar.monthrange(year, month)[1]))


def period(start: dt.date, cycle: str) -> tuple[dt.date, dt.date]:
    """The paid-until day and the licence's valid-until day of a period
    starting on `start`: the grace days are the ones the provider retries a
    failed renewal in."""
    paid_until = add_cycle(start, cycle)
    return paid_until, paid_until + dt.timedelta(days=settings.GRACE_DAYS)


# -------------------------------------------------------------------- orders

def sellable_app(app_id: str, quantity: int = 1) -> App:
    app = App.objects.public().filter(app_id=app_id, kind__in=constants.SELLABLE_KINDS).select_related("publisher").first()
    if app is None:
        raise BillingError(404, "no_such_app", f"The store does not list {app_id}")
    if app.is_free or not app.price:
        raise BillingError(400, "free_app", f"{app.name} is free: nothing to pay")
    if app.lifecycle == "withdrawn":
        raise BillingError(409, "withdrawn", f"{app.name} is withdrawn: it is not sold any more")
    if app.kind != "app":
        product = app.product
        if quantity < 1 or (app.kind == "goods" and quantity > product.stock):
            raise BillingError(409, "out_of_stock", f"{app.name}: only {product.stock} left" if product.stock else f"{app.name} is sold out")
        if app.kind == "offer" and quantity < product.min_order:
            raise BillingError(400, "below_minimum", f"{app.name} is sold from {product.min_order} {product.unit_name}")
    return app


def _record(payment: Payment) -> Payment:
    """What follows every payment the portal writes: its invoice or credit
    note (tax.py), and what it earns an affiliate or takes back from one
    (affiliates/services.py)."""
    from ..affiliates import services as affiliates

    tax.issue_invoice(payment)
    affiliates.payment_recorded(payment)
    return payment


def _must_sell() -> None:
    missing = missing_settings()
    if missing:
        raise BillingError(503, "not_configured", "The store is not set up to sell: " + ", ".join(missing))


def open_order(app: App, *, name: str, unit: Decimal, currency: str, cycle: str, source: str, email: str = "", language: str = "", code: str = "",
               country: str = "", buyer=None, quantity: int = 1, delivery: Decimal = Decimal("0"), checkout=None) -> Order:
    """An order at a price the caller names: a listing's (create_order), or
    an offer of the store's own (storage/services.py)."""
    _must_sell()
    order = Order.objects.create(
        app=app, app_name=name, amount=unit * quantity + delivery, currency=currency.upper(), list_price=unit,
        quantity=quantity, delivery_charge=delivery, checkout=checkout,
        country=tax.clean_country(country), buyer=buyer if getattr(buyer, "is_authenticated", False) else None,
        code=code[:40], code_applied=False,   # discount codes are not built: the code is kept, the price is the list price
        cycle=cycle, provider=settings.PAYMENT_PROVIDER, source=source, payer_email=email, language=language[:8])
    audit(None, "order.open", "order", order.public_id, app=app.app_id, amount=money(order.amount), currency=order.currency, source=source)
    return order


def create_order(app_id: str, *, source: str = "store", email: str = "", language: str = "", code: str = "", promote: str = "",
                 country: str = "", ref: str = "", via: str = "", buyer=None, quantity: int = 1, delivery: Decimal = Decimal("0"),
                 checkout=None) -> Order:
    _must_sell()
    app = sellable_app(app_id, quantity)
    order = open_order(app, name=app.name, unit=app.product.price_for(quantity) if app.kind == "offer" else app.price, currency=app.currency,
                       cycle=CYCLES.get(app.pricing_model, ""), source=source, email=email, language=language, code=code, country=country,
                       buyer=buyer, quantity=quantity, delivery=delivery, checkout=checkout)
    if promote:   # the token of the advertisement the buyer last clicked, kept by their store
        from ..promote import services as advertising
        advertising.order_opened(order, promote)
    if ref or via:   # the token of an affiliate's link to this product, and of the last link followed (affiliates/)
        from ..affiliates import services as affiliates
        affiliates.order_opened(order, ref, via)
    return order


def order_by_secret(public_id: str, secret: str | None) -> Order:
    order = Order.objects.select_related("app__publisher").filter(public_id=public_id).first()
    if order is None or secret is None or not hmac.compare_digest(order.secret, secret):
        raise BillingError(404, "no_such_order", "No such order")
    return order


def checkout_url(order: Order) -> str:
    return f"{settings.BASE_URL}/pay/{order.public_id}/"


def order_page_url(order: Order) -> str:
    return f"{settings.BASE_URL}/orders/{order.public_id}/?secret={order.secret}"


def provider_to_pay(*orders: Order) -> Provider:
    """The provider the buyer of these unpaid orders is sent to: the one the
    store sells through now, also for an order opened under another - unless
    a payment there is still being confirmed."""
    _must_sell()
    provider = providers.current()
    for order in orders:
        if order.provider == provider.key:
            continue
        if order.status == Order.PENDING and order.provider_transaction:
            raise BillingError(409, "pending", "A payment for this order is being confirmed. Wait for its result before you pay again.")
        order.provider = provider.key
        order.save(update_fields=["provider"])
    return provider


def purchase(reference: str, *, amount: Decimal, currency: str, name: str, detail: str, path: str = "", **more) -> Purchase:
    """What a provider is asked to take, with the addresses the buyer comes
    back to: under `path`, the pages of an order when there is none."""
    root = settings.BASE_URL + (path or f"/pay/{reference}/")
    return Purchase(reference=reference, amount=amount, currency=currency, name=name, detail=detail, return_url=root + "return/",
                    cancel_url=root + "cancel/", **more)


def _tried(status: str, transaction_id: str) -> str:
    return transaction_id if status == Order.FAILED else ""


def order_purchase(order: Order) -> Purchase:
    return purchase(order.public_id, amount=order.amount, currency=order.currency, name=order.app_name, detail=order.app.app_id,
                    language=order.language, email=order.payer_email, cycle=order.cycle, renewal=order.list_price if order.cycle else None,
                    tried=_tried(order.status, order.provider_transaction))


def basket_purchase(checkout, orders: list[Order]) -> Purchase:
    return purchase(checkout.public_id, amount=checkout.total, currency=checkout.currency, name=", ".join(o.app_name for o in orders),
                    detail=f"{len(orders)} order(s)", language=orders[0].language if orders else "", email=checkout.payer_email,
                    tried=_tried(orders[0].status, orders[0].provider_transaction) if orders else "")


def order_public(order: Order) -> dict:
    """The order as its buyer's store reads it (Purchase.cpp)."""
    out = {"order_id": order.public_id, "app": order.app.app_id, "app_name": order.app_name, "amount": money(order.amount),
           "currency": order.currency, "list_price": money(order.list_price), "code": order.code, "code_applied": order.code_applied,
           "status": order.status, "created_at": order.created.strftime("%Y-%m-%dT%H:%M:%SZ"), "cycle": order.cycle}
    if order.paid_at:
        out.update({"paid_at": order.paid_at.strftime("%Y-%m-%d"), "licence_id": order.licence_id, "receipt_no": order.receipt_no or 0})
    if order.is_paid:
        out["licence"] = order.licence
    if order.cycle:
        out.update({"paid_until": order.paid_until.isoformat() if order.paid_until else "",
                    "valid_until": order.valid_until.isoformat() if order.valid_until else "",
                    "subscription_status": order.subscription_status})
    if order.revoked:
        out.update({"revoked": True, "revoked_at": order.revoked_at.strftime("%Y-%m-%d"), "revoked_reason": order.revoked_reason})
    if order.refunded:
        out["refunded"] = money(order.refunded)
    payments = list(order.payments.all())
    if payments:
        numbers = dict(order.invoices.values_list("payment_id", "number"))
        out["payments"] = [{"kind": p.kind, "at": p.at.strftime("%Y-%m-%d"), "amount": money(p.amount), "currency": p.currency,
                            "receipt_no": p.receipt_no or 0, **({"invoice_no": numbers[p.pk]} if p.pk in numbers else {})} for p in payments]
    return out


def issue(order: Order) -> str:
    """The order's licence token, with what the purchase includes."""
    return licence_key().issue(
        licence_id=order.licence_id, app=order.app.app_id, order_id=order.public_id,
        issued=(order.paid_at or timezone.now()).strftime("%Y-%m-%d"), updates=order.updates or "always",
        updates_until=order.updates_until.isoformat() if order.updates_until else "",
        valid_until=order.valid_until.isoformat() if order.valid_until else "")


def send_receipt(order: Order) -> None:
    """The buyer's mail: what was bought and the link that reaches the
    order again. A mail that cannot go out does not undo the sale."""
    if not order.payer_email:
        return
    try:
        send_mail(f"UltraStore: your purchase of {order.app_name}",
                  render_to_string("mail/receipt.txt", {"order": order, "link": order_page_url(order), "amount": money(order.amount)}),
                  None, [order.payer_email])
    except Exception as error:   # noqa: BLE001 - SMTP fails in many ways
        log.warning("Receipt for order %s not sent: %s", order.public_id, error)


# ------------------------------------------------------ the provider reports

CHARGES = (Payment.SALE, Payment.RENEWAL)


def _given_back(order: Order, payment_id: str) -> Decimal:
    """What of one payment has gone back already."""
    return sum((p.amount for p in order.payments.all() if p.is_reversal and p.reverses == payment_id), Decimal("0"))


def _end_at_provider(order: Order) -> None:
    try:
        provider_of(order).end_recurring(order.rec_payment_id)
    except ProviderError as refused:
        raise _refused(refused) from refused


def _not_renewed(order: Order, by: str) -> None:
    """The subscription is cancelled, now, and why. What was kept first
    stays: the provider's own word comes after the store's."""
    order.subscription_status = "cancelled"
    if order.cancelled_at is None:
        order.cancelled_at, order.cancelled_by = timezone.now(), by


def _stop_charging(order: Order, because: str) -> None:
    """The licence is taken back, or the buyer's bank asked for the money:
    the buyer is charged no more. A provider that does not end the
    recurring payment now is asked again every day (end_due)."""
    if not order.cycle or order.subscription_status == "cancelled":
        return
    _not_renewed(order, Order.BY_REFUND)
    if not order.rec_payment_id:
        order.note(f"{because}: the provider named no recurring payment to end")
        return
    try:
        _end_at_provider(order)
    except BillingError as refused:
        log.warning("The recurring payment of order %s is not ended: %s", order.public_id, refused)
        order.recurring_end_due = True
        order.note(f"{because}: the recurring payment is not ended yet, it is tried again every day - {refused.description}")
    else:
        order.note(f"{because}: the recurring payment is ended")


def _is_not_owed(order: Order, payment_id: str) -> bool:
    return bool(payment_id) and f"payment {payment_id} of " in order.notes


def _not_owed(order: Order, report: Report, why: str, recurring: str = "") -> None:
    """Money the provider took and the store owes nothing for: given back at
    once, and the recurring payment it came from is ended. What the provider
    refuses is left on the order for the operator."""
    if _is_not_owed(order, report.payment):
        return   # the repeat of the report
    provider = providers.get(report.provider)
    left = []
    try:
        provider.refund(report.payment, amount=report.amount, currency=report.currency, whole=True, reference=order.public_id, note=why,
                        once=f"not-owed-{report.payment}")
    except ProviderError as refused:
        left.append(f"give it back by hand - {refused}")
    if recurring:
        try:
            provider.end_recurring(recurring)
            ended = True
        except ProviderError as refused:
            ended = False
            left.append(f"the recurring payment {recurring} is not ended - {refused}")
        if recurring == order.rec_payment_id:   # asked again every day until it is
            order.recurring_end_due = not ended
    order.note(f"payment {report.payment} of {report.money}, {why}: " + ("; ".join(left) if left else "given back"))
    order.save(update_fields=["notes", "recurring_end_due"])
    audit(None, "order.not_owed", "order", order.public_id, payment=report.payment, amount=report.money, why=why, left=bool(left))
    if left:
        log.warning("Order %s: payment %s is not owed: %s", order.public_id, report.payment, "; ".join(left))


def _dispute(order: Order, report: Report) -> None:
    """The buyer's bank asks for the money back and the provider has not
    decided: nobody is charged again who disputes a payment, and the
    licence stays until the dispute is lost."""
    if f"payment {report.payment} is disputed" in order.notes:
        return
    order.note(f"payment {report.payment} is disputed{report.because}: answer it at the provider")
    _stop_charging(order, "disputed")
    order.save()
    audit(None, "order.disputed", "order", order.public_id, app=order.app.app_id, payment=report.payment, reason=report.reason)


def _chargeback(order: Order, report: Report, *, shared: bool = False) -> None:
    """A chargeback on any of the order's payments takes the licence back;
    the provider's repeat of the report changes nothing. `shared`: the
    payment was a basket's, and this order lost its own part of it."""
    if order.payments.filter(kind=Payment.CHARGEBACK, reverses=report.payment).exists():
        return
    charged = next((p for p in order.payments.all() if p.kind in CHARGES and p.provider_transaction == report.payment), None)
    amount = charged.amount - _given_back(order, report.payment) if charged else order.amount
    if report.amount and report.currency == order.currency and not shared:
        amount = min(amount, report.amount)
    if amount <= 0:   # given back before the bank asked
        return
    _record(Payment.objects.create(
        order=order, kind=Payment.CHARGEBACK, amount=amount, currency=order.currency, provider_transaction="",
        reverses=report.payment, note="chargeback" + report.because, **split.reversal_split(order, report.payment, amount)))
    order.refunded += amount
    order.status = Order.CHARGEBACK
    order.revoked_at = timezone.now()
    order.revoked_reason = "chargeback"
    _stop_charging(order, "chargeback")
    order.save()
    audit(None, "order.chargeback", "order", order.public_id, app=order.app.app_id, amount=money(amount))


def _settle(order: Order, report: Report) -> Order:
    """A processed payment: the order is paid, its licence issued, its
    payment recorded with the split, the tax and what follows."""
    now = timezone.now()
    order.status = Order.PAID
    order.paid_at = now
    order.provider = report.provider   # the one that has the money, should the store have changed it meanwhile
    order.provider_transaction = report.payment
    order.payer_email = order.payer_email or report.payer_email[:254]
    order.rec_payment_id = report.recurring
    order.licence_id = secrets.token_hex(8)
    # What the purchase includes is the listing's as it stands when the order is paid.
    order.updates = order.app.updates_period
    order.updates_until = order.app.updates_until if order.app.updates_period == "until" else None
    if order.cycle:
        order.paid_until, order.valid_until = period(now.date(), order.cycle)
        order.subscription_status = "active"
    order.receipt_no = next_receipt_no()
    order.licence = issue(order)
    order.save()
    _record(Payment.objects.create(
        order=order, kind=Payment.SALE, amount=order.amount, currency=order.currency,
        provider_transaction=report.payment, receipt_no=order.receipt_no, **split.sale_split(order, order.amount)))
    audit(None, "order.paid", "order", order.public_id, app=order.app.app_id, amount=money(order.amount), currency=order.currency,
          receipt=order.receipt_no)
    from ..promote import services as advertising
    advertising.order_paid(order)
    if order.is_product:
        from ..shops import services as shops
        shops.order_paid(order)
    if order.is_storage:
        from ..storage import services as storage
        storage.order_paid(order)
    transaction.on_commit(lambda: send_receipt(order))
    return order


def _renew(order: Order, report: Report) -> BillingError | None:
    """A subscription's later payment: the next period, the licence
    re-issued under its id."""
    if Payment.objects.filter(order=order, kind__in=CHARGES, provider_transaction=report.payment).exists() and report.payment:
        return None   # the repeat of a report
    if order.revoked:
        _not_owed(order, report, "a renewal after the licence was taken back", report.recurring or order.rec_payment_id)
        return None
    if report.recurring and report.recurring != order.rec_payment_id:
        _not_owed(order, report, "a renewal of a second subscription", report.recurring)
        return None
    if report.amount != order.list_price or report.currency != order.currency:
        order.note(f"renewal {report.payment}: the provider reports {report.money}, not {money(order.list_price)} {order.currency} - not applied")
        order.save(update_fields=["notes"])
        return BillingError(400, "amount_mismatch", "The amount paid is not the subscription's")
    # The next period starts where the paid one ends, or today when that is past.
    today = timezone.localdate()
    start = max(order.paid_until, today) if order.paid_until else today
    order.paid_until, order.valid_until = period(start, order.cycle)
    if order.subscription_status != "cancelled":   # charged just before the buyer ended it: the period is theirs, and the last
        order.subscription_status = "active"
    order.licence = issue(order)
    order.save()
    number = next_receipt_no()
    _record(Payment.objects.create(
        order=order, kind=Payment.RENEWAL, amount=order.list_price, currency=order.currency,
        provider_transaction=report.payment, receipt_no=number, **split.sale_split(order, order.list_price)))
    audit(None, "order.renewed", "order", order.public_id, app=order.app.app_id, amount=money(order.list_price), receipt=number,
          paid_until=order.paid_until.isoformat())
    return None


def _subscription(order: Order, report: Report) -> BillingError | None:
    """What a provider says of a subscription's later payments and its end."""
    if order.cycle and not order.paid_at and report.kind != Report.RENEWED:
        return None   # it ends without ever having been paid: there was nothing here to end
    if not order.cycle or not order.paid_at:
        raise BillingError(409, "not_a_subscription", "The order is not a paid subscription")
    if report.recurring and not order.rec_payment_id:
        order.rec_payment_id = report.recurring
    elif report.kind != Report.RENEWED and report.recurring and report.recurring != order.rec_payment_id:
        return None   # the recurring payment of a purchase paid twice, which was ended
    if report.kind == Report.RENEWED:
        return _renew(order, report)
    if report.kind == Report.RENEWAL_FAILED:
        if order.subscription_status == "cancelled":
            return None
        order.subscription_status = "failing"
        order.note(f"renewal failed{report.because}, paid until {order.paid_until}")
    else:
        if order.subscription_status == "cancelled" and not order.recurring_end_due:
            return None   # the provider's word on what the store asked for
        _not_renewed(order, Order.BY_PROVIDER)
        order.recurring_end_due = False
        order.note(f"the recurring payment has ended at the provider{report.because}")
    order.save()
    return None


def _first_payment(orders: list[Order], checkout, report: Report) -> BillingError | None:
    """What a provider says of the payment of an order, or of one basket's
    several orders."""
    unpaid = [order for order in orders if not order.paid_at]
    if report.kind == Report.PAID:
        if not unpaid:
            if orders[0].provider_transaction != report.payment and not orders[0].payments.filter(provider_transaction=report.payment).exists():
                _not_owed(orders[0], report, "paid a second time", report.recurring if report.recurring != orders[0].rec_payment_id else "")
            return None   # else the provider repeats a report it got no answer to
        amount, currency = (checkout.total, checkout.currency) if checkout else (orders[0].amount, orders[0].currency)
        if report.amount != amount or report.currency != currency:
            for order in orders:
                order.status = Order.PENDING
                order.provider_transaction = report.payment
                order.note(f"amount mismatch: the provider reports {report.money}" + (" for the basket" if checkout else ""))
                order.save(update_fields=["status", "provider_transaction", "notes"])
            log.warning("Order %s: the provider reports %s, not %s %s", report.reference, report.money, amount, currency)
            return BillingError(400, "amount_mismatch", f"The amount paid is not the {'basket' if checkout else 'order'}'s")
        for order in unpaid:
            _settle(order, report)
        return None
    for order in unpaid:
        order.status = report.kind if report.kind in (Order.CANCELLED, Order.FAILED) else Order.PENDING
        order.provider_transaction = report.payment
        order.note(f"{report.kind}{report.because}")
        order.save()
    return None


def _went_back(orders: list[Order], checkout, report: Report) -> None:
    """What a provider says of money that goes back."""
    if report.kind in (Report.DISPUTED, Report.CHARGEBACK):
        for order in orders:
            if report.kind == Report.DISPUTED:
                _dispute(order, report)
            else:
                _chargeback(order, report, shared=checkout is not None)
        return
    if report.kind == Report.REFUND_FAILED:
        for order in orders[:1]:
            if f"refund {report.refund} " in order.notes:
                continue
            order.note(f"refund {report.refund} of {report.money} did not arrive{report.because}: the provider has the money again, give it back another way")
            order.save(update_fields=["notes"])
            audit(None, "order.refund_failed", "order", order.public_id, refund=report.refund, amount=report.money, reason=report.reason)
            log.warning("Order %s: refund %s did not arrive", order.public_id, report.refund)
        return
    # Money given back on the provider's own pages, or by the portal, which has written it down then.
    if Payment.objects.filter(kind=Payment.REFUND, provider_transaction=report.refund).exists() or any(_is_not_owed(o, report.payment) for o in orders):
        return
    charged = {o: next((p for p in o.payments.all() if p.kind in CHARGES and p.provider_transaction == report.payment), None) for o in orders}
    left = {o: charged[o].amount - _given_back(o, report.payment) if charged[o] else Decimal("0") for o in orders}
    # Of a basket's payment only the whole can be told apart: which order a part of it was for, the provider does not know.
    total = sum(left.values())
    if not report.amount or report.currency != orders[0].currency or report.amount > total or checkout is not None and report.amount != total:
        for order in orders:
            order.note(f"refund {report.refund} of {report.money}, made at the provider, is not in the books here: it fits no payment of the order")
            order.save(update_fields=["notes"])
        log.warning("Order %s: refund %s made at the provider fits no payment", orders[0].public_id, report.refund)
        return
    for order in orders:
        if left[order] > 0:
            _refunded(order, charged[order], left[order] if checkout is not None else report.amount, None, refund_id=report.refund,
                      note="made at the provider" + report.because)


def _orders(report: Report) -> tuple[list[Order], object]:
    """The orders a report is about, locked, and the basket they were paid
    with: by the store's own id of the purchase, else - a dispute knows the
    payment alone - by the provider's."""
    from ..shops.models import Checkout

    locked = Order.objects.select_for_update().select_related("app")
    if report.reference:
        order = locked.filter(public_id=report.reference).first()
        if order is not None:
            return [order], None
        checkout = Checkout.objects.filter(public_id=report.reference).first()
        return (list(locked.filter(checkout=checkout).order_by("id")), checkout) if checkout else ([], None)
    if not report.payment:
        return [], None
    paid = Payment.objects.filter(order__provider=report.provider, kind__in=CHARGES, provider_transaction=report.payment)
    orders = list(locked.filter(pk__in=list(paid.values_list("order_id", flat=True))).order_by("id"))
    return orders, orders[0].checkout if orders and orders[0].checkout_id else None


def _apply(report: Report):
    orders, checkout = _orders(report)
    if not orders:
        from ..promote import services as advertising
        topup, refused = advertising.topup_reported(report)
        if topup is None:
            raise BillingError(404, "no_such_order", "The report names no order of ours")
        return topup, refused
    first = orders[0]
    if first.paid_at and first.provider != report.provider and report.kind != Report.PAID:
        raise BillingError(400, "other_provider", f"The order was paid through {first.provider}")
    if report.kind in (Report.RENEWED, Report.RENEWAL_FAILED, Report.ENDED):
        return first, _subscription(first, report)
    if report.kind in (Report.DISPUTED, Report.CHARGEBACK, Report.REFUNDED, Report.REFUND_FAILED) and first.paid_at:
        return first, _went_back(orders, checkout, report)
    return first, _first_payment(orders, checkout, report)


def apply(report: Report):
    """What a provider reported, done: the order it is about (the first of a
    basket's, or the top-up). A report that is refused although it is the
    provider's - another amount than the order's - leaves its note on the
    order, which is what the operator looks for, and raises after that."""
    with transaction.atomic():
        about, refused = _apply(report)
    if refused is not None:
        raise refused
    return about


def test_report(order: Order, kind: str = Report.PAID, *, amount: str = "", payment: str = "") -> Report:
    """The test provider's report on an order: what its button says, and
    what the tests make happen."""
    later = kind in (Report.RENEWED, Report.RENEWAL_FAILED)
    return dummy.report(kind, order.public_id, parse_money(amount) if amount else (order.list_price if later else order.amount), order.currency,
                        payment=payment, recurring=(order.rec_payment_id or "R" + order.public_id[:10]) if order.cycle else "",
                        payer_email=order.payer_email)


# ---------------------------------------------------- the buyer's own doings

def cancel_subscription(order: Order, *, because: str = "cancelled by the buyer", by: str = Order.BY_BUYER) -> Order:
    """The buyer ends the subscription: the provider charges no more, and
    the licence lasts until the paid period ends."""
    if not order.cycle or not order.paid_at:
        raise BillingError(409, "not_a_subscription", "The order is not a paid subscription")
    if order.subscription_status == "cancelled":
        return order
    if order.rec_payment_id:
        _end_at_provider(order)
    _not_renewed(order, by)
    order.note(because)
    order.save(update_fields=["subscription_status", "cancelled_at", "cancelled_by", "notes"])
    audit(None, "order.subscription_cancel", "order", order.public_id, app=order.app.app_id)
    return order


def signed_path(path: str, *, now: int | None = None) -> tuple[str, int]:
    """A path with nginx's secure link on it (secure_link_md5
    "$secure_link_expires$uri <secret>"), and when it ends."""
    expires = int(now if now is not None else time.time()) + settings.RESTRICTED_TTL
    digest = hashlib.md5(f"{expires}{path} {settings.RESTRICTED_SECRET}".encode()).digest()   # noqa: S324 - nginx's scheme
    return f"{path}?md5={base64.urlsafe_b64encode(digest).decode().rstrip('=')}&expires={expires}", expires


def link_is_valid(path: str, md5: str, expires: str, *, now: int | None = None) -> bool:
    """Whether a signed path is still good - what nginx decides in
    production, here for a developer's machine."""
    try:
        until = int(expires)
    except (TypeError, ValueError):
        return False
    if until < int(now if now is not None else time.time()) or not settings.RESTRICTED_SECRET:
        return False
    digest = hashlib.md5(f"{until}{path} {settings.RESTRICTED_SECRET}".encode()).digest()   # noqa: S324
    return hmac.compare_digest(base64.urlsafe_b64encode(digest).decode().rstrip("="), md5 or "")


def restricted_packages(app: App):
    """The app's packages a buyer may fetch: those of its published releases."""
    return Package.objects.filter(release__app=app, release__state=Release.PUBLISHED)


def download_url(order: Order, file: str) -> dict:
    """A link to one of the app's restricted packages, for this order's
    buyer: `file` as the catalog's URL names it, restricted/<sha256>.<format>."""
    if not order.is_paid:
        raise BillingError(409, "not_paid", "The order is not paid" if not order.paid_at else "The licence was taken back: " + order.revoked_reason)
    if order.valid_until and order.valid_until < timezone.localdate():
        raise BillingError(409, "expired", f"The subscription ended on {order.paid_until}")
    if not settings.RESTRICTED_SECRET:
        raise BillingError(503, "not_configured", "Signed download links are not configured")
    name = file.removeprefix("restricted/")
    sha256, _, fmt = name.partition(".")
    if not file.startswith("restricted/") or not order.app.restricted_packages \
            or not restricted_packages(order.app).filter(sha256=sha256, format=fmt).exists():
        raise BillingError(404, "no_such_file", "The file is not one of the app's restricted packages")
    path, expires = signed_path(f"/v1/restricted/{name}")
    return {"url": settings.BASE_URL + path, "expires": expires}


# ------------------------------------------------------------- the operator

def paid_total(order: Order) -> Decimal:
    return sum((p.amount for p in order.payments.all() if p.kind in (Payment.SALE, Payment.RENEWAL)), Decimal("0"))


def refundable(order: Order) -> tuple[Payment | None, Decimal]:
    """The payment a refund takes back next, and what is left of it: the
    latest that has not gone back whole."""
    for payment in reversed([p for p in order.payments.all() if p.kind in CHARGES]):
        left = payment.amount - _given_back(order, payment.provider_transaction)
        if left > 0:
            return payment, left
    return None, Decimal("0")


def refund_made(order: Order, once: str, amount: str = "") -> bool:
    """Whether the refund of this name was made already: asked for again, it
    is answered and not made a second time, whatever the provider would do.
    The same name for another amount is a mistake, and refused."""
    made = order.payments.filter(kind=Payment.REFUND, once=once).first() if once else None
    if made is None:
        return False
    if amount and parse_money(amount) != made.amount:
        raise BillingError(409, "already_made", f"This refund was made already, with {money(made.amount)} {made.currency}")
    return True


def _refunded(order: Order, payment: Payment, value: Decimal, actor, *, refund_id: str, note: str, revoke: bool | None = None, once: str = "") -> None:
    """Money of this payment has gone back: written down, and the licence
    taken back when everything paid is refunded, when a subscription's
    running period is - nobody has paid for it any more - or when asked."""
    running = [p for p in order.payments.all() if p.kind in CHARGES][-1]
    period_back = bool(order.cycle) and payment.pk == running.pk and _given_back(order, payment.provider_transaction) + value >= payment.amount
    order.refunded += value
    take_back = revoke if revoke is not None else period_back or order.refunded >= paid_total(order)
    _record(Payment.objects.create(
        order=order, kind=Payment.REFUND, amount=value, currency=order.currency, provider_transaction=refund_id,
        reverses=payment.provider_transaction, receipt_no=next_receipt_no(), note=note[:300], once=once or None,
        **split.reversal_split(order, payment.provider_transaction, value)))
    if take_back:
        if not order.revoked:
            order.status = Order.REFUNDED
            order.revoked_at = timezone.now()
            order.revoked_reason = "refund"
        _stop_charging(order, "refunded")
    order.save()
    audit(actor, "order.refund", "order", order.public_id, app=order.app.app_id, amount=money(value), revoked=bool(take_back), note=note)


@transaction.atomic
def refund(order: Order, actor, *, amount: str = "", revoke: bool | None = None, note: str = "", once: str = "") -> Order:
    """Money given back through the provider the order was paid with: the
    latest payment there is still something of, what is left of it or
    `amount`. `once` names this refund where a request can come twice: the
    second finds it made (refund_made)."""
    order = Order.objects.select_for_update().select_related("app").get(pk=order.pk)
    if refund_made(order, once, amount):
        return order
    if not order.paid_at:
        raise BillingError(409, "not_paid", "The order is not paid")
    if not any(p.kind in CHARGES for p in order.payments.all()):
        raise BillingError(404, "no_such_payment", "The order has no payment to refund")
    payment, left = refundable(order)
    if payment is None:
        raise BillingError(400, "bad_amount", f"The order has 0.00 {order.currency} left to refund")
    value = parse_money(amount) if amount else left
    if value is None or value <= 0 or value != value.quantize(Decimal("0.01")):
        raise BillingError(400, "bad_amount", "The amount is not a number above zero")
    if value > left:
        raise BillingError(400, "bad_amount", f"The latest payment has {money(left)} {order.currency} left to refund")
    try:   # an order paid with a basket shares the provider's payment: its own part of it, never the whole
        refund_id = provider_of(order).refund(payment.provider_transaction, amount=value, currency=order.currency,
                                              whole=value == payment.amount and not order.checkout_id, reference=order.public_id, note=note,
                                              once=f"{order.public_id}-{once}" if once else "")
    except ProviderError as refused:
        raise _refused(refused) from refused
    _refunded(order, payment, value, actor, refund_id=refund_id, note=note, revoke=revoke, once=once)
    return order


# ------------------------------------------- recurring payments still to end

def end_due(actor=None, *, order: Order | None = None) -> tuple[int, int]:
    """The recurring payments the provider did not end when the licence was
    taken back, asked for again - every day by a timer (`ultrastore-portal
    money maintain`), or one of them from the operator's page. How many are
    ended now, and how many are still due."""
    due = Order.objects.filter(recurring_end_due=True)
    ended = left = 0
    for pk in list((due.filter(pk=order.pk) if order else due).values_list("pk", flat=True)):
        with transaction.atomic():
            found = Order.objects.select_for_update().select_related("app").get(pk=pk)
            if not found.recurring_end_due:
                continue
            try:
                _end_at_provider(found)
            except BillingError as refused:
                left += 1
                log.warning("The recurring payment of order %s is still not ended: %s", found.public_id, refused)
                if order is not None:
                    raise
                continue
            ended += 1
            found.recurring_end_due = False
            found.note("the recurring payment is ended")
            found.save(update_fields=["recurring_end_due", "notes"])
            audit(actor, "order.recurring_ended", "order", found.public_id, app=found.app.app_id)
    return ended, left


def licence_status(licence_id: str) -> dict:
    """Whether a licence stands - an app that is online may ask; an app
    that is not trusts the signed token until valid_until."""
    order = Order.objects.select_related("app").filter(licence_id=licence_id).exclude(licence_id="").first()
    if order is None or not order.paid_at:
        raise BillingError(404, "no_such_licence", "No such licence")
    if order.revoked:
        status = "revoked"
    elif order.valid_until and order.valid_until < timezone.localdate():
        status = "expired"
    else:
        status = "valid"
    return {"licence_id": licence_id, "app": order.app.app_id, "status": status, "cycle": order.cycle,
            "valid_until": order.valid_until.isoformat() if order.valid_until else "", "revoked_reason": order.revoked_reason}
