"""What the cloud storage earns and costs, for the team's application
UltraCloud Admin (Apps/UltraCloudAdmin), under <root>/v1/storage/admin/
(storage/economics.py, storage/hosters.py):

  GET    economics?from=2026-12-01&to=2026-12-31[&step=day|week|month]
                                 the figures of a range, what there is now,
                                 and the range before it
  GET    hosters                 the hosters with all their prices, and what
                                 the payment provider keeps
  POST   hosters                 {name, address?} -> the hoster (201)
  PUT    hosters/{id}            {name?, address?}
  DELETE hosters/{id}            not one that kept files
  POST   hosters/{id}/prices     {valid_from, currency, rate?, gigabyte?, per_gigabyte?, free_gigabytes?,
                                  per_million_writes?, free_writes?, per_million_reads?, free_reads?,
                                  per_gigabyte_out?, free_gigabytes_out?, monthly?} -> the hoster;
                                 the price of a day that has one is corrected
  DELETE hosters/{id}/prices/{price id}
  PUT    payments                {percent, fixed}: what the payment provider keeps of a payment
  GET    plans                   the offers with their state today and their
                                 subscriptions, and what holds for everybody
  POST   plans                   {gigabytes, title?, monthly?, yearly?, active?, starts?, ends?} -> the
                                 offer (201); a price or a day of null or "" is none
  PUT    plans/{id}              the same, what is left out stays as it is
  DELETE plans/{id}              not one that somebody bought
  PUT    settings                {free_gb?, currency?, chatcube_paid_mb?, chatcube_free_mb?}

The bearer is an operator's session (POST <root>/v1/operators/signin). Every
operator reads; prices and offers are changed by who manages the money
(`money.manage`), and each change stands in the audit log.

Amounts are texts with a point ("12.90"), so that no cent is lost on the
way; days are ISO 8601. `cost.complete` false says that files were kept with
no price entered: the cost is more than it says. An amount of null is not
known.

Errors are {"error", "error_description"} with a 4xx status.
"""

from __future__ import annotations

import datetime as dt

from django.db import transaction
from django.db.models import Count, Exists, OuterRef, Q
from django.http import JsonResponse
from django.utils import timezone

from ..accounts import operators
from ..billing import services as billing
from ..storage import economics, objects, services
from ..storage import hosters as books
from ..storage.models import RENEWED, HosterPrice, StorageHoster, StoragePlan, StoragePurchase
from .feedback import Refused, bearer, body_of, optional_text, route, text

__all__ = ["route", "figures", "hosters", "hoster_add", "hoster_put", "hoster_delete", "price_put", "price_delete", "payments",
           "plans", "plan_add", "plan_put", "plan_delete", "settings_put"]


def _who(request, *, changing: bool = False, area: str = "plans"):
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    if not operators.opens(user, area):
        raise Refused(403, "forbidden", f"The role {user.role} does not open this")
    if changing and not user.may("money.manage"):
        raise Refused(403, "forbidden", f"The role {user.role} reads and changes nothing here")
    return user


def _done(change, *args, **named):
    """A change of storage/'s own, its refusal as this service's."""
    try:
        return change(*args, **named)
    except services.Refused as refused:
        raise Refused(400, "invalid", str(refused)) from None


def _day(value, name: str) -> dt.date:
    try:
        return dt.date.fromisoformat(value)
    except (TypeError, ValueError):
        raise Refused(400, "bad_request", f"{name} is a day, such as 2026-12-31") from None


def figures(request):
    _who(request, area="figures")
    today = timezone.localdate()
    begin, end = request.GET.get("from"), request.GET.get("to")
    return _done(economics.figures, _day(begin, "from") if begin else today.replace(day=1), _day(end, "to") if end else today, request.GET.get("step", ""))


# ------------------------------------------------------------- the hosters

def _amount(value) -> str:
    """A number of the database without the noughts it was filled up with."""
    out = f"{value:f}"
    return out.rstrip("0").rstrip(".") if "." in out else out


def _card(hoster: StorageHoster, used) -> dict:
    return {"id": hoster.pk, "name": hoster.name, "address": hoster.address, "in_use": used is not None and hoster.pk == used.pk,
            "kept_files": hoster.days.exists(),
            "prices": [{"id": price.pk, "valid_from": price.valid_from.isoformat(), "currency": price.currency, "gigabyte": price.gigabyte,
                        **{name: _amount(getattr(price, name)) for name in books.AMOUNTS}} for price in hoster.prices.all()]}


def _hoster(pk: int) -> StorageHoster:
    hoster = StorageHoster.objects.filter(pk=pk).first()
    if hoster is None:
        raise Refused(404, "no_such_hoster", "There is no such hoster")
    return hoster


def hosters(request):
    _who(request)
    used = books.in_use()
    return {"currency": services.setting("currency"),
            "payments": {"percent": services.setting("payment_percent"), "fixed": services.setting("payment_fixed")},
            "hosters": [_card(hoster, used) for hoster in StorageHoster.objects.prefetch_related("prices")]}


def hoster_add(request):
    user, body = _who(request, changing=True), body_of(request)
    hoster = _done(books.save_hoster, text(body, "name", 80), text(body, "address", 200), user)
    return JsonResponse(_card(hoster, books.in_use()), status=201)


def hoster_put(request, pk: int):
    user, body, hoster = _who(request, changing=True), body_of(request), _hoster(pk)
    name, address = optional_text(body, "name", 80), optional_text(body, "address", 200)
    _done(books.save_hoster, hoster.name if name is None else name, hoster.address if address is None else address, user, hoster)
    return _card(hoster, books.in_use())


def hoster_delete(request, pk: int):
    user, hoster = _who(request, changing=True), _hoster(pk)
    _done(books.delete_hoster, hoster, user)
    return {"deleted": True}


def price_put(request, pk: int):
    user, hoster, body = _who(request, changing=True), _hoster(pk), body_of(request)
    gigabyte = body.get("gigabyte", HosterPrice.THOUSAND)
    if not isinstance(gigabyte, int) or isinstance(gigabyte, bool):
        raise Refused(400, "bad_request", "gigabyte is how many bytes one has")
    amounts = {}
    for name in books.AMOUNTS:
        value = body.get(name)
        if value is not None and (isinstance(value, bool) or not isinstance(value, (str, int, float))):
            raise Refused(400, "bad_request", f"{name} is a number")
        amounts[name] = "" if value is None else str(value).strip()
    _done(books.save_price, hoster, _day(body.get("valid_from"), "valid_from"), text(body, "currency", 8, 1), gigabyte, amounts, user)
    return _card(hoster, books.in_use())


def price_delete(request, pk: int, price: int):
    user, hoster = _who(request, changing=True), _hoster(pk)
    row = hoster.prices.filter(pk=price).first()
    if row is None:
        raise Refused(404, "no_such_price", "There is no such price")
    books.delete_price(row, user)
    return _card(hoster, books.in_use())


def payments(request):
    user, body = _who(request, changing=True), body_of(request)
    for name in ("percent", "fixed"):
        value = optional_text(body, name, 16)
        if value is not None:
            _done(services.set_setting, "payment_" + name, value or "0", user)
    return {"percent": services.setting("payment_percent"), "fixed": services.setting("payment_fixed")}


# -------------------------------------------------------------- the offers

SETTINGS = ("free_gb", "currency", "chatcube_paid_mb", "chatcube_free_mb")


def _settings() -> dict:
    return {name: services.setting(name) for name in SETTINGS}


def _plans():
    return StoragePlan.objects.annotate(subscribers=Count("purchases", filter=Q(purchases__order__subscription_status__in=RENEWED)),
                                        bought=Exists(StoragePurchase.objects.filter(plan=OuterRef("pk")))).order_by(*StoragePlan._meta.ordering)   # counting drops the order


def _plan_card(plan: StoragePlan) -> dict:
    """`state`: on_sale, coming, over, off; or too_small, on sale and shown
    to nobody, because everybody has as much without paying."""
    state = plan.state
    if state == plan.ON_SALE and plan.gigabytes <= services.free_gigabytes():
        state = "too_small"
    return {"id": plan.pk, "gigabytes": plan.gigabytes, "title": plan.title, "name": plan.name, "size": plan.size, "active": plan.active, "state": state,
            **{pricing: None if price is None else f"{price:.2f}" for pricing, price in (("monthly", plan.monthly), ("yearly", plan.yearly))},
            **{name: day and day.isoformat() for name, day in (("starts", plan.starts), ("ends", plan.ends))},
            "subscribers": plan.subscribers, "bought": plan.bought}


def _plan(pk: int) -> StoragePlan:
    plan = _plans().filter(pk=pk).first()
    if plan is None:
        raise Refused(404, "no_such_plan", "There is no such offer")
    return plan


def plans(request):
    _who(request)
    return {**_settings(), "selling": billing.selling() and objects.connected(), "plans": [_plan_card(plan) for plan in _plans()]}


def _save_plan(body: dict, user, plan: StoragePlan | None) -> StoragePlan:
    """The offer as the call wants it; what it leaves out is as it was, or
    as nothing was said."""
    was = {"gigabytes": "", "title": "", "monthly": None, "yearly": None, "starts": None, "ends": None, "active": True}
    if plan is not None:
        was = {name: getattr(plan, name) for name in was}
    given = {name: body[name] if name in body else value for name, value in was.items()}
    if not isinstance(given["active"], bool):
        raise Refused(400, "bad_request", "active is true or false")
    for name in ("gigabytes", "monthly", "yearly"):
        if name in body and (isinstance(body[name], bool) or not isinstance(body[name], (str, int, float, type(None)))):
            raise Refused(400, "bad_request", f"{name} is a number")
    for name in ("title", "starts", "ends"):
        if name in body and not isinstance(body[name], (str, type(None))):
            raise Refused(400, "bad_request", f"{name} is a text")
    words = {name: "" if value is None else str(value) for name, value in given.items() if name != "active"}
    return _done(services.save_plan, words["gigabytes"], words["title"], words["monthly"], words["yearly"], given["active"], user,
                 starts=words["starts"], ends=words["ends"], plan=plan)


def plan_add(request):
    user = _who(request, changing=True)
    return JsonResponse(_plan_card(_plan(_save_plan(body_of(request), user, None).pk)), status=201)


def plan_put(request, pk: int):
    user = _who(request, changing=True)
    return _plan_card(_plan(_save_plan(body_of(request), user, _plan(pk)).pk))


def plan_delete(request, pk: int):
    user = _who(request, changing=True)
    _done(services.delete_plan, _plan(pk), user)
    return {"deleted": True}


def settings_put(request):
    user, body = _who(request, changing=True), body_of(request)
    with transaction.atomic():   # all of them, or none
        for name in SETTINGS:
            value = optional_text(body, name, 16)
            if value is not None and value != services.setting(name):
                _done(services.set_setting, name, value, user)
    return _settings()
