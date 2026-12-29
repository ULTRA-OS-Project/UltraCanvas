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

The bearer is an operator's session (POST <root>/v1/operators/signin). Every
operator reads; the prices are changed by who manages the money
(`money.manage`), and each change stands in the audit log.

Amounts are texts with a point ("12.90"), so that no cent is lost on the
way; days are ISO 8601. `cost.complete` false says that files were kept with
no price entered: the cost is more than it says. An amount of null is not
known.

Errors are {"error", "error_description"} with a 4xx status.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt

from django.http import JsonResponse
from django.utils import timezone

from ..accounts import operators
from ..storage import economics, services
from ..storage import hosters as books
from ..storage.models import HosterPrice, StorageHoster
from .feedback import Refused, bearer, body_of, optional_text, route, text

__all__ = ["route", "figures", "hosters", "hoster_add", "hoster_put", "hoster_delete", "price_put", "price_delete", "payments"]


def _who(request, *, changing: bool = False):
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    if changing and not operators.allowed(user.role, "money.manage"):
        raise Refused(403, "forbidden", f"The role {user.role} reads the figures and changes no price")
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
    _who(request)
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
