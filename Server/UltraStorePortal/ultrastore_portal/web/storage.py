"""Cloud storage's pages: what an account may keep online and the offers to
have more (/storage/), buying one, and the operator's page where the free
amount and the offers are set (/operator/storage/). What the operator
decides for one account is storage_accounts.py.
"""

from __future__ import annotations

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.db.models import Count
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.cache import never_cache

from ..billing import services as billing
from ..billing import tax
from ..storage import files, objects, services, sharing
from ..storage.models import RENEWED, StoragePlan, StoragePurchase, size_text
from .utils import operator_required, too_many


class CountryForm(forms.Form):
    """What the store must know to sell to somebody signed in: the country
    its VAT is reckoned for, when the store reckons tax."""

    country = forms.ChoiceField(label="Your country", choices=[], help_text="The price includes the VAT of your country; the invoice names it.")

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        if tax.configured():
            self.fields["country"].choices = tax.countries()
            self.fields["country"].initial = settings.SELLER_COUNTRY
        else:
            del self.fields["country"]


def subscribe(request, order_now, *, title: str, price, currency: str, lead: str):
    """The page before the payment, for the storage and for the plans
    (plans.py): what it costs, the buyer's country, and on to the payment of
    the order that `order_now(country)` makes."""
    form = CountryForm(request.POST if request.method == "POST" else None)
    if request.method == "POST" and form.is_valid():
        if too_many(request, "checkout", 30, 3600):
            form.add_error(None, "Too many orders from this address. Try again later.")
        else:
            try:
                order = order_now(form.cleaned_data.get("country", ""))
            except (services.Refused, billing.BillingError) as refused:
                form.add_error(None, str(refused))
            else:
                request.session.setdefault("orders", {})[order.public_id] = order.secret
                request.session.modified = True
                return redirect("pay:handoff", order.public_id)
    return render(request, "form_page.html", {"form": form, "title": title, "submit": f"Continue to pay {price:.2f} {currency}", "lead": lead})


@never_cache
def home(request):
    """The free amount and the offers, for everybody; and what the account
    has, for who is signed in. No page until there is a storage."""
    offers = services.offers(request.user)
    mine = services.purchases(request.user) if request.user.is_authenticated else []
    if not objects.connected() and not mine:
        raise Http404
    have = {(p.gigabytes, p.order.cycle) for p in mine if p.lasts and p.renews}
    cycles = {pricing: cycle for pricing, cycle in billing.CYCLES.items() if any(plan.price(pricing) for plan in offers)}
    rows = [{"plan": plan, "prices": [{"pricing": pricing, "price": plan.price(pricing), "yours": (plan.gigabytes, cycle) in have}
                                      for pricing, cycle in cycles.items()]} for plan in offers]
    usage = files.usage(request.user) if request.user.is_authenticated else None
    return render(request, "storage/home.html", {
        "usage": usage, "percent": min(100, round(100 * usage.used / usage.limit)) if usage and usage.limit else 0,
        "offers": rows, "cycles": cycles.values(), "mine": mine, "support": settings.SUPPORT_EMAIL, "currency": services.setting("currency"), "free": size_text(base := services.base_gigabytes(request.user)), "some_free": base > 0,
        "chat_paid": services.paid_chat_file_bytes(), "chat_free": services.chat_file_bytes([]),
        "limit": size_text(services.limit_gigabytes(request.user, mine)), "stopped": services.stopped(request.user), "renewed": sum(p.renews for p in mine)})


@login_required
def buy(request, gigabytes: int, pricing: str):
    plan = next((offer for offer in services.offers(request.user) if offer.gigabytes == gigabytes), None)   # today's one of this size
    price = plan and plan.price(pricing)
    if price is None:
        raise Http404
    cycle, currency = billing.CYCLES[pricing], services.setting("currency")
    lead = (f"For the account {request.user.email}. {plan.size} is all of the account's storage, the free amount included. It is a subscription: "
            f"{price:.2f} {currency} now and every {cycle} until you cancel it. You pay on the payment provider's page; the store never sees your card.")
    if any(p.renews for p in services.purchases(request.user)):
        lead += " The storage you pay for now is not renewed any more once this is paid; what is left of its paid time is not refunded."
    return subscribe(request, lambda country: services.buy(request.user, plan, pricing, country=country),
                     title=f"Cloud storage: {plan.name}", price=price, currency=currency, lead=lead)


@operator_required(to="money.manage")
def operator_storage(request):
    """The variables: the free amount, the currency, the offers."""
    if request.method == "POST":
        action, given = request.POST.get("action", ""), request.POST
        try:
            if action == "settings":
                for name in services.DEFAULTS:   # each of the page's forms has its own of them
                    if name in given and given[name].strip() != services.setting(name):
                        services.set_setting(name, given[name], request.user)
                messages.success(request, "Saved.")
            elif action == "plan":
                before = get_object_or_404(StoragePlan, pk=int(given["plan"])) if given.get("plan", "").isdecimal() else None
                plan = services.save_plan(given.get("gigabytes", ""), given.get("title", ""), given.get("monthly", ""), given.get("yearly", ""), bool(given.get("active")), request.user,
                                          starts=given.get("starts", ""), ends=given.get("ends", ""), plan=before)
                messages.success(request, f"{plan.name}: saved.")
            else:
                raise services.Refused("Nothing was chosen.")
        except services.Refused as refused:
            messages.error(request, str(refused))
        return redirect("operator:storage")
    paying = dict(StoragePurchase.objects.filter(order__subscription_status__in=RENEWED).values_list("plan")
                  .annotate(Count("id")).order_by())
    offered = {plan.pk for plan in services.offers()}
    return render(request, "operator/storage.html", {
        "free_gb": services.setting("free_gb"), "currency": services.setting("currency"), "missing": billing.missing_settings(),
        "unconnected": objects.missing_settings(), "kept": files.totals(),
        "chatcube_paid_mb": services.setting("chatcube_paid_mb"), "chatcube_free_mb": services.setting("chatcube_free_mb"),
        "plans": [{"plan": plan, "offered": plan.pk in offered, "paying": paying.get(plan.pk, 0)} for plan in StoragePlan.objects.all()]})


@operator_required(to="reports.handle")
def operator_shared(request):
    """A file that was reported: nobody fetches it any more, or again."""
    if request.method == "POST":
        word, because = request.POST.get("word", ""), request.POST.get("because", "")
        try:
            if request.POST.get("action") == "allow":
                sharing.allow(word, request.user)
                messages.success(request, "The file can be fetched again.")
            else:
                sharing.stop(word, because, request.user)
                messages.success(request, "Stopped: nobody can fetch this file any more.")
        except services.Refused as refused:
            messages.error(request, str(refused))
    return redirect("operator:storage")
