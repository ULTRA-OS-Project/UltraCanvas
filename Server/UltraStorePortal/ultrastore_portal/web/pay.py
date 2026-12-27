"""The pages a buyer sees around a payment: the hand-off to the provider,
where the provider sends them back, the order with its licence and
downloads; and buying from an app's web page.

Version: 0.23.0 - whichever provider the store sells through (send_on, billing/providers/)
Version: 0.22.0 - an order of the store's cloud storage: nothing to install (_then)
Version: 0.1.0
"""

from __future__ import annotations

import logging

from django import forms
from django.conf import settings
from django.http import Http404, HttpResponse, HttpResponseRedirect
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.http import require_POST
from django.views.static import serve

from ..billing import services as billing
from ..billing import tax
from ..billing.models import Order
from ..billing.providers import Provider, ProviderError, Purchase, Report, dummy
from .storefront import public_app_or_404
from .utils import too_many

log = logging.getLogger(__name__)


class BuyForm(forms.Form):
    email = forms.EmailField(label="Your email", help_text="The receipt and the link to your purchase go there.")
    country = forms.ChoiceField(label="Your country", choices=[], help_text="The price includes the VAT of your country; the invoice names it.")

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        # Asked only when the store reckons tax (billing/tax.py).
        if tax.configured():
            self.fields["country"].choices = tax.countries()
            self.fields["country"].initial = settings.SELLER_COUNTRY
        else:
            del self.fields["country"]


def buy(request, app_id: str):
    """Buying from the app's page: an email for the receipt, then the
    provider. The native store buys through POST /v1/checkout instead."""
    app = public_app_or_404(app_id)
    if app.is_free or not billing.selling():
        return redirect(app)
    form = BuyForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        if too_many(request, "checkout", 30, 3600):
            form.add_error(None, "Too many orders from this address. Try again later.")
        else:
            try:
                from .promote import clicked_token
                from .affiliates import last_click, ref_for
                order = billing.create_order(app.app_id, source="web", email=form.cleaned_data["email"], promote=clicked_token(request, app),
                                             country=form.cleaned_data.get("country", ""), ref=ref_for(request, app), via=last_click(request),
                                             buyer=request.user)
            except billing.BillingError as refused:
                form.add_error(None, refused.description)
            else:
                request.session.setdefault("orders", {})[order.public_id] = order.secret
                request.session.modified = True
                return redirect("pay:handoff", order.public_id)
    return render(request, "form_page.html", {
        "form": form, "title": f"Buy {app.name}", "submit": f"Continue to pay {app.price_label()}",
        "lead": "You pay on the payment provider's page; the store never sees your card. "
                "Buying inside the UltraStore app installs the licence for you - on the web you get it by mail."})


def _order(public_id: str) -> Order:
    return get_object_or_404(Order.objects.select_related("app__publisher"), public_id=public_id)


def _checkout(public_id: str):
    """A basket's payment (shops/): several orders, one transaction."""
    from ..shops.models import Checkout
    return Checkout.objects.filter(public_id=public_id).first()


def _message(request, title: str, text: str, *, status: int = 200, **more):
    return render(request, "pay/message.html", {"title": title, "text": text, **more}, status=status)


def send_on(request, provider: Provider, purchase: Purchase, title: str, **more):
    """The buyer on their way to the provider's page: sent there, or with a
    form that is posted there at once. (The test provider has no page: its
    button is on one of the portal's.)"""
    try:
        to = provider.hand_off(purchase)
    except ProviderError as refused:
        log.error("%s did not open the payment of %s: %s", provider.name, purchase.reference, refused)
        return _message(request, "The payment page did not open", f"{provider.name} did not answer as it should. Nothing was charged; "
                                                                  "try again in a few minutes.", status=502, **more)
    if to.fields is None:
        response = HttpResponseRedirect(to.url, status=303)
        response["Cache-Control"] = "no-store"
        return response
    return render(request, "pay/handoff.html", {
        "title": title, "provider": provider, "purchase": purchase, "amount": billing.money(purchase.amount),
        "renewal": billing.money(purchase.renewal) if purchase.renewal is not None else "", "pay_url": to.url, "fields": to.fields})


def _checkout_handoff(request, checkout):
    orders = list(checkout.orders.select_related("app__publisher"))
    done_url = f"/basket/done/{checkout.public_id}/?secret={checkout.secret}"
    if checkout.paid:
        return redirect(done_url)
    try:
        provider = billing.provider_to_pay(*orders)
    except billing.BillingError as refused:
        return _message(request, "The payment page did not open", refused.description, status=refused.status)
    if provider.key == "test":
        return render(request, "pay/test_checkout.html", {"checkout": checkout, "orders": orders, "amount": billing.money(checkout.total)})
    return send_on(request, provider, billing.basket_purchase(checkout, orders), f"{len(orders)} order{'' if len(orders) == 1 else 's'}")


def _then(order: Order) -> str:
    """What becomes of a paid purchase by itself."""
    return "Your account has the storage" if order.is_storage else "UltraStore picks the licence up on its own"


def handoff(request, public_id: str):
    """The page that sends the buyer on to the provider."""
    checkout = _checkout(public_id)
    if checkout is not None:
        return _checkout_handoff(request, checkout)
    order = _order(public_id)
    if order.paid_at:
        return render(request, "pay/message.html", {"title": "Already paid", "order": order,
                                                    "text": f"{order.app_name} is paid for. {_then(order)}; you can close this page."})
    try:
        provider = billing.provider_to_pay(order)
    except billing.BillingError as refused:
        return _message(request, "The payment page did not open", refused.description, status=refused.status, order=order)
    if provider.key == "test":
        return render(request, "pay/test.html", {"order": order, "amount": billing.money(order.amount), "list_price": billing.money(order.list_price)})
    return send_on(request, provider, billing.order_purchase(order), order.app_name, order=order)


TEST_OUTCOMES = {"paid": Report.PAID, "failed": Report.FAILED}


@require_POST
def test_pay(request, public_id: str):
    """The test provider's button: the report a provider would send,
    through the code every provider's goes through."""
    if settings.PAYMENT_PROVIDER != "test":
        raise Http404
    checkout = _checkout(public_id)
    order = checkout.orders.first() if checkout is not None else _order(public_id)
    kind = TEST_OUTCOMES.get(request.POST.get("outcome", "paid"))
    if kind is None:
        return redirect("pay:cancel", public_id)
    try:
        billing.apply(dummy.report(kind, checkout.public_id, checkout.total, checkout.currency, payer_email=checkout.payer_email)
                      if checkout is not None else billing.test_report(order, kind))
    except billing.BillingError as refused:
        return _message(request, "The payment was refused", refused.description, status=400, order=order)
    return redirect("pay:return", public_id)


def returned(request, public_id: str):
    """Where the provider sends the buyer back. It proves nothing: the
    order is paid when the provider's own report said so."""
    checkout = _checkout(public_id)
    if checkout is not None:
        if request.session.get("checkouts", {}).get(public_id) == checkout.secret:
            return redirect(f"/basket/done/{checkout.public_id}/?secret={checkout.secret}")
        return render(request, "pay/message.html", {"title": "Thank you", "ok": checkout.paid,
                                                    "text": "Your order is paid." if checkout.paid else "The payment is being confirmed; the receipt comes by mail."})
    order = _order(public_id)
    secret = request.session.get("orders", {}).get(order.public_id)
    if secret == order.secret:
        return redirect(f"/orders/{order.public_id}/?secret={order.secret}")
    if order.paid_at:
        text = f"{order.app_name} is yours. Receipt no. {order.receipt_no}, {billing.money(order.amount)} {order.currency}."
        if order.cycle:
            text += f" The subscription renews every {order.cycle}; {'the storage page' if order.is_storage else 'UltraStore'} shows it and lets you cancel it."
        text += f" {_then(order)}; you can close this page."
        return render(request, "pay/message.html", {"title": "Thank you", "order": order, "text": text, "ok": True})
    return render(request, "pay/message.html", {
        "title": "Thank you", "order": order,
        "text": f"The payment for {order.app_name} is being confirmed. UltraStore shows the purchase as soon as the confirmation arrives; you can close this page."})


def cancelled(request, public_id: str):
    checkout = _checkout(public_id)
    if checkout is not None:
        for order in checkout.orders.filter(status=Order.OPEN):
            order.status = Order.CANCELLED
            order.note("the buyer came back by the cancel link")
            order.save(update_fields=["status", "notes"])
        return render(request, "pay/message.html", {"title": "Nothing was charged", "text": "The purchase was cancelled. Your basket is empty; you can shop again."})
    order = _order(public_id)
    if order.status == Order.OPEN:
        order.status = Order.CANCELLED
        order.note("the buyer came back by the cancel link")
        order.save(update_fields=["status", "notes"])
    return render(request, "pay/message.html", {"title": "Nothing was charged", "order": order,
                                                "text": f"The purchase of {order.app_name} was cancelled. You can close this page and try again."})


def _own_order(request, public_id: str) -> Order:
    try:
        return billing.order_by_secret(public_id, request.GET.get("secret"))
    except billing.BillingError:
        raise Http404 from None


def order_page(request, public_id: str):
    """The buyer's page of a purchase, reached by the link with the
    order's secret: its state, the licence, the receipt, the downloads."""
    order = _own_order(request, public_id)
    # Somebody signed in who opens their own purchase - the order's address
    # is the account's - makes it the account's.
    if order.buyer_id is None and request.user.is_authenticated and order.payer_email and order.payer_email.lower() == request.user.email.lower():
        order.buyer = request.user
        order.save(update_fields=["buyer"])
    release = order.app.latest_release() if order.is_paid and not order.is_product and not order.is_storage else None
    from .shops import order_context
    response = render(request, "pay/order.html", {
        "order": order, "app": order.app, "amount": billing.money(order.amount), "release": release,
        "packages": list(release.packages.all()) if release else [], "restricted": order.app.restricted_packages,
        "payments": order.payments.all(), "expired": bool(order.valid_until and order.valid_until < timezone.localdate()), **order_context(order)})
    response["Cache-Control"] = "no-store"   # the link carries the order's secret; so does the page
    return response


def order_licence(request, public_id: str):
    """The licence as the file an app looks for beside its executable."""
    order = _own_order(request, public_id)
    if not order.is_paid:
        raise Http404
    response = HttpResponse(order.licence + "\n", content_type="text/plain; charset=utf-8")
    response["Content-Disposition"] = 'attachment; filename="licence.ulic"'
    return response


def order_download(request, public_id: str, pk: int):
    """A package for this order's buyer: a signed link made at the click,
    so it is never stale on the page."""
    order = _own_order(request, public_id)
    package = get_object_or_404(billing.restricted_packages(order.app), pk=pk)
    if not order.app.restricted_packages:
        return redirect("store:download", order.app.app_id, package.pk)
    try:
        return redirect(billing.download_url(order, f"restricted/{package.file_name}")["url"])
    except billing.BillingError as refused:
        return render(request, "pay/message.html", {"title": "The download is not available", "order": order, "text": refused.description}, status=409)


@require_POST
def order_unsubscribe(request, public_id: str):
    order = _own_order(request, public_id)
    try:
        billing.cancel_subscription(order)
    except billing.BillingError as refused:
        return render(request, "pay/message.html", {"title": "The subscription was not cancelled", "order": order, "text": refused.description},
                      status=refused.status)
    return redirect(f"/orders/{order.public_id}/?secret={order.secret}")


def restricted_file(request, path: str):
    """A developer's machine only: what nginx's secure link does in
    production (deploy/nginx.conf) - the file for a link that is signed and
    not over, 403 without one, 410 after it."""
    uri = f"/v1/restricted/{path}"
    md5, expires = request.GET.get("md5", ""), request.GET.get("expires", "")
    if not md5 or not expires:
        return HttpResponse(status=403)
    if not billing.link_is_valid(uri, md5, expires):
        return HttpResponse(status=410 if expires.isdigit() and billing.link_is_valid(uri, md5, expires, now=0) else 403)
    return serve(request, path, document_root=settings.PUBLISH_DIR / "v1" / "restricted")

