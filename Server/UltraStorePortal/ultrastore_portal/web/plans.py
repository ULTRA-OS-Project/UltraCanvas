"""The paid plans' pages: every plan that can be bought and what the account
has (/plans/), buying one, and the operator's page where they are set
(/operator/plans/). The cloud storage's offers are storage.py's; /plans/
leads to them.
"""

from __future__ import annotations

from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.db.models import Count
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.cache import never_cache

from ..billing import services as billing
from ..plans import registry, services
from ..plans.models import Plan, PlanPurchase
from ..storage import services as storage
from ..storage.models import RENEWED
from .storage import subscribe
from .utils import operator_required


@never_cache
def home(request):
    """What can be bought, for everybody; and what the account has, for who
    is signed in."""
    mine = services.purchases(request.user) if request.user.is_authenticated else []
    have = {(p.plan_id, p.order.cycle) for p in mine if p.lasts and p.renews}
    offers = services.offers()
    products = []
    for key, product in registry.PRODUCTS.items():
        rows = [{"plan": plan, "prices": [{"pricing": pricing, "cycle": cycle, "price": plan.price(pricing), "yours": (plan.pk, cycle) in have}
                                          for pricing, cycle in billing.CYCLES.items()]} for plan in offers if plan.product == key]
        # Two of one product, both renewed: the provider did not end the one that was replaced.
        twice = sum(p.product == key and p.renews for p in mine) > 1
        if rows or twice:
            products.append({"product": product, "rows": rows, "twice": twice})
    return render(request, "plans/home.html", {"products": products, "mine": mine, "currency": services.currency(), "storage": storage.offers(request.user)})


@login_required
def buy(request, product: str, code: str, pricing: str):
    plan = next((offer for offer in services.offers() if (offer.product, offer.code) == (product, code)), None)
    price = plan and plan.price(pricing)
    if price is None:
        raise Http404
    cycle, currency = billing.CYCLES[pricing], services.currency()
    lead = (f"For the account {request.user.email}. {'. '.join(plan.lines)}. It is a subscription: {price:.2f} {currency} now and every {cycle} until you cancel it. "
            "You pay on the payment provider's page; the store never sees your card.")
    before = next((p for p in services.purchases(request.user) if p.product == product and p.renews), None)
    if before is not None:
        lead += f" {before.name}, which you pay for now, is not renewed any more once this is paid; what is left of its paid time is not refunded."
    return subscribe(request, lambda country: services.buy(request.user, plan, pricing, country=country), title=plan.name, price=price, currency=currency, lead=lead)


# ------------------------------------------------------------- the operator

GRANT = "grant:"   # the names of a plan's fields for what it allows: grant:ai.models


def _given(product: str, post) -> dict:
    """What a form says the plan allows, by the registry's names."""
    return {key: post.getlist(GRANT + key) if entitlement.kind == registry.CHOICES else post.get(GRANT + key, "")
            for key, entitlement in registry.PRODUCTS[product].entitlements.items()}


def _form(product: str, plan: Plan | None, post=None) -> dict:
    """One plan's form: as the plan is, or as it was sent when it was
    refused, so that nothing has to be typed again."""
    fields = ("code", "name", "summary", "monthly", "yearly", "rank")
    if post is not None:
        values, active, grants = {name: post.get(name, "") for name in fields}, bool(post.get("active")), _given(product, post)
    elif plan is not None:
        values, active, grants = {name: value if (value := getattr(plan, name)) is not None else "" for name in fields}, plan.active, plan.grants
    else:
        values, active, grants = {**dict.fromkeys(fields, ""), "rank": "0"}, False, {}
    return {**values, "product": product, "plan": plan, "active": active, "id": f"plan-{plan.pk}" if plan else f"new-{product}", "open": post is not None, "grants": [
        {"name": GRANT + key, "key": key, "about": about, "value": grants.get(key, ""),
         "choices": [(word, label, word in (grants.get(key) or [])) for word, label in about.choices]}
        for key, about in registry.PRODUCTS[product].entitlements.items() if about.kind != registry.ALWAYS]}


@operator_required(to="money.manage")
def operator_plans(request):
    """The plans of every product but the cloud storage: what each allows,
    its prices, and whether it is offered."""
    refused_form = None
    if request.method == "POST":
        given, action = request.POST, request.POST.get("action", "")
        plan = get_object_or_404(Plan, pk=int(given["plan"]), product__in=registry.PRODUCTS) if given.get("plan", "").isdecimal() else None
        product = plan.product if plan else given.get("product", "")
        try:
            if action == "delete" and plan is not None:
                services.delete_plan(plan, request.user)
                messages.success(request, f"{plan.name}: deleted.")
            elif action == "plan" and product in registry.PRODUCTS:
                saved = services.save_plan(request.user, product=product, code=given.get("code", ""), name=given.get("name", ""), summary=given.get("summary", ""),
                                           monthly=given.get("monthly", ""), yearly=given.get("yearly", ""), rank=given.get("rank", ""),
                                           active=bool(given.get("active")), grants=_given(product, given), plan=plan)
                messages.success(request, f"{saved.name}: saved.")
            else:
                raise services.Refused("Nothing was chosen.")
        except services.Refused as refused:
            messages.error(request, str(refused))
            if action == "plan" and product in registry.PRODUCTS:
                refused_form = _form(product, Plan.objects.get(pk=plan.pk) if plan else None, given)
        if refused_form is None:
            return redirect("operator:plans")
    paying = dict(PlanPurchase.objects.filter(order__subscription_status__in=RENEWED).values_list("plan").annotate(Count("id")).order_by())
    bought = set(PlanPurchase.objects.values_list("plan", flat=True))

    def form(product, plan=None):
        mine = refused_form is not None and refused_form["product"] == product and refused_form["plan"] == plan
        return refused_form if mine else _form(product, plan)

    plans = list(Plan.objects.all())
    return render(request, "operator/plans.html", {
        "missing": billing.missing_settings(), "currency": services.currency(), "products": [
            {"key": key, "product": product, "on_sale": services.on_sale(key), "new": form(key),
             "plans": [{"plan": plan, "form": form(key, plan), "paying": paying.get(plan.pk, 0), "bought": plan.pk in bought} for plan in plans if plan.product == key]}
            for key, product in registry.PRODUCTS.items()]})
