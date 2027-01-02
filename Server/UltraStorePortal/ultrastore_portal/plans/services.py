"""The paid plans of our services: what the operator offers, what an account
has of it, and buying one.

- **A plan is a row** (/operator/plans/): what it allows, its name and its
  prices. What can be a plan at all, and what one can allow, is registry.py.
- **A product is sold once the server says so** (ULTRASTORE_PORTAL_PLANS).
  The plans can be prepared before, and nobody can pay for a service that
  does not run yet.
- **What was bought stays as it was bought**: its name, its price and what it
  allows. A changed plan, or one switched off, is for new buyers.
- **One plan of a product at a time.** Another one of the same product takes
  the place of the one before, which is not renewed any more once the new
  one is paid; what was paid for it stays paid until its period ends. The
  plans of two products have nothing to do with each other, nor with the
  cloud storage.
- **Buying is an order like any other** (billing/services.py), as it is for
  the cloud storage: every one names one row of the App table (`listing`), of
  a kind of its own that no list, no catalog and no other checkout carries.

The cloud storage's offers are storage/'s; `catalogue` lists both. ChatCube's
paid account is a storage plan (decided 2026-12-24): none of these is one.
"""

from __future__ import annotations

import re

from django.conf import settings
from django.db import IntegrityError, transaction
from django.db.models import Q
from django.urls import reverse
from django.utils import timezone

from ..billing import services as billing
from ..billing.models import Order
from ..storage import services as storage
from ..storage.models import RENEWED
from ..storage.services import Refused
from ..store import constants
from ..store.models import App, Publisher
from ..store.services import audit
from . import registry
from .models import Plan, PlanPurchase

LISTING_ID = "eu.ultraos.plans"
PUBLISHER_SLUG = "ultraos-services"
CODE = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*")


def currency() -> str:
    """Of every plan: the cloud storage's, so that one page has one."""
    return storage.setting("currency")


# --------------------------------------------------------------- the offers

def _line(text: str, most: int, what: str) -> str:
    text = " ".join(text.split())
    if len(text) > most:
        raise Refused(f"{what} has at most {most} characters.")
    return text


def save_plan(actor, *, name: str, grants: dict, product: str = "", code: str = "", summary: str = "", monthly: str = "", yearly: str = "", rank: str = "0",
              active: bool = False, plan: Plan | None = None) -> Plan:
    """A new plan of `product` under `code`, or everything else of this one
    (`plan`) as it is from now on."""
    new = plan is None
    if new:
        if product not in registry.PRODUCTS:
            raise Refused("There is no such product.")
        if len(code) > 40 or not CODE.fullmatch(code):
            raise Refused("A plan's code is small letters and digits, with a hyphen between words: pro, or pro-plus.")
        plan = Plan(product=product, code=code)
    name = _line(name, 60, "A plan's name")
    if not name:
        raise Refused("A plan needs a name.")
    prices = {"monthly": storage.price_of(monthly), "yearly": storage.price_of(yearly)}
    if active and not any(prices.values()):
        raise Refused("A plan needs a price a month, a price a year, or both.")
    if not re.fullmatch("[0-9]{1,4}", rank.strip() or "0"):
        raise Refused("A plan's place is a whole number from 0 to 9999.")
    try:
        plan.grants = registry.clean(plan.product, grants)
    except registry.Wrong as wrong:
        raise Refused(str(wrong)) from None
    plan.name, plan.summary, plan.active, plan.rank = name, _line(summary, 200, "What a buyer reads"), active, int(rank.strip() or "0")
    plan.monthly, plan.yearly = prices["monthly"], prices["yearly"]
    try:
        with transaction.atomic():
            plan.save()
    except IntegrityError:
        raise Refused(f"{plan.of.name} has a plan with the code {plan.code} already.") from None
    audit(actor, "plans.plan", "plan", f"{plan.product}/{plan.code}", new=new, name=plan.name, active=active, grants=plan.grants,
          **{pricing: str(price or "") for pricing, price in prices.items()})
    return plan


@transaction.atomic
def delete_plan(plan: Plan, actor) -> None:
    """A plan that nobody ever bought, gone. One that was bought is part of
    the books: it is switched off."""
    plan = Plan.objects.select_for_update().get(pk=plan.pk)
    if plan.purchases.exists():
        raise Refused(f"{plan.name} was bought, so it stays in the books. Switch it off.")
    audit(actor, "plans.plan.delete", "plan", f"{plan.product}/{plan.code}", name=plan.name)
    plan.delete()


def on_sale(product: str) -> bool:
    """Whether the service behind a product runs, as the server says."""
    return product in settings.PLANS


def offers() -> list[Plan]:
    """What can be bought now."""
    if not billing.selling():
        return []
    products = list(registry.PRODUCTS)
    return sorted((plan for plan in Plan.objects.filter(active=True, product__in=products) if on_sale(plan.product)), key=lambda plan: products.index(plan.product))


def catalogue() -> list[dict]:
    """Everything that is sold by subscription, the cloud storage first, as
    a program reads it (api/plans.py): a plan's product and code, its name,
    its prices, what it allows, and the page each price is bought on."""
    chat = storage.paid_chat_file_bytes()
    rows = [("storage", f"{plan.gigabytes}gb", "", {"storage.bytes": storage.to_bytes(plan.gigabytes), **({"chatcube.file_bytes": chat} if chat else {})},
             "storage:buy", [plan.gigabytes], plan) for plan in storage.offers()]
    rows += [(plan.product, plan.code, plan.summary, registry.told(plan.product, plan.grants), "plans:buy", [plan.product, plan.code], plan) for plan in offers()]
    answer = []
    for product, code, summary, grants, page, where, plan in rows:
        prices = {pricing: f"{plan.price(pricing):.2f}" for pricing in billing.CYCLES if plan.price(pricing)}
        answer.append({"product": product, "plan": code, "name": plan.name, "summary": summary, **prices, "grants": grants,
                       "pages": {pricing: reverse(page, args=[*where, pricing]) for pricing in prices}})
    return answer


# ------------------------------------------------------- what a person has

def purchases(user) -> list[PlanPurchase]:
    """The plans this account paid for and still has - and a subscription
    that ran out with no word of its end from the provider: it gives nothing
    any more, but it is still the buyer's to cancel."""
    return list(PlanPurchase.objects.select_related("order", "plan").filter(
        Q(order__valid_until__gte=timezone.localdate()) | Q(order__subscription_status__in=RENEWED),
        order__buyer=user, order__status=Order.PAID, order__revoked_at__isnull=True,
    ).order_by("product", "-order__valid_until", "-pk"))


# ------------------------------------------------------------------ buying

@transaction.atomic
def listing() -> App:
    """The one row every plan's order names, made for the first of them,
    with a publisher that has no members: the store sells it itself."""
    row = App.objects.filter(kind=constants.PLAN).order_by("pk").first()
    if row is None:
        publisher = Publisher.objects.create(slug=storage.unused(Publisher, "slug", PUBLISHER_SLUG), name="ULTRA OS Services", state=Publisher.APPROVED)
        row = App.objects.create(app_id=storage.unused(App, "app_id", LISTING_ID), publisher=publisher, kind=constants.PLAN, name="Paid plan", visibility="hidden")
    return row


def buy(user, plan: Plan, pricing: str, *, country: str = "") -> Order:
    """An order for this plan, by the month or by the year ("monthly",
    "yearly"): the account's, which has the plan once it is paid."""
    price = plan.price(pricing)
    if price is None or plan not in offers():
        raise Refused("This is not offered.")
    if user.state == user.DELETING:
        raise Refused("This account is being deleted. Keep the account first, then buy a plan for it.")
    cycle = billing.CYCLES[pricing]
    if any(p.lasts and p.renews and p.plan_id == plan.pk and p.order.cycle == cycle for p in purchases(user)):
        raise Refused(f"You have {plan.name} already, and it is renewed every {cycle}.")
    with transaction.atomic():
        order = billing.open_order(listing(), name=plan.name, unit=price, currency=currency(), cycle=cycle, source="web", email=user.email, country=country, buyer=user)
        PlanPurchase.objects.create(order=order, plan=plan, product=plan.product, name=plan.name, grants=plan.grants)
    return order


def order_paid(order: Order) -> None:
    """A plan was paid (billing/services.py): the one of the same product it
    replaces is not renewed any more. After the commit, because it asks the
    payment provider, which must not undo a payment."""
    if order.buyer_id is None:   # the account's row is gone: nobody's other orders are this one's
        return
    earlier = Order.objects.filter(buyer_id=order.buyer_id, plan__product=order.plan.product, paid_at__lt=order.paid_at)
    transaction.on_commit(lambda: storage.end_renewals(earlier, f"replaced by order {order.public_id}"))


# ------------------------------------------------- the account that leaves

def renewed_for(user):
    """The account's plans that are paid again when their period ends."""
    return Order.objects.filter(buyer=user, app__kind=constants.PLAN, subscription_status__in=RENEWED)
