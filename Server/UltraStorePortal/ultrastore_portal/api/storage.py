"""Cloud storage, as an application asks for it (storage/services.py):

    GET /v1/storage/plans    what every account has free, and what can be bought
    GET /v1/storage          what one account may keep: Authorization: Bearer <access token>
                             of the account's sign-in

An application compares `limit_bytes` with what the storage service says is
used, and opens `url` in the browser for who wants more. A change of the
limit is there the moment the payment provider's report is in.

Version: 0.1.0
"""

from __future__ import annotations

from django.urls import reverse
from django.views.decorators.http import require_GET

from ..identity import hosts, provider
from ..storage import services
from .views import answer, error


def _url() -> str:
    return hosts.store_root() + reverse("storage:home")


def _sold(gigabytes) -> dict:
    return {"gigabytes": gigabytes, "bytes": services.to_bytes(gigabytes)}


@require_GET
def plans(request):
    return answer({
        "free_bytes": services.to_bytes(services.free_gigabytes()), "currency": services.setting("currency"), "url": _url(),
        "plans": [{**_sold(plan.gigabytes), "name": plan.name, **{pricing: f"{plan.price(pricing):.2f}" for pricing in ("monthly", "yearly") if plan.price(pricing)}}
                  for plan in services.offers()]})


@require_GET
def mine(request):
    header = request.headers.get("Authorization", "")
    user = provider.person_of(header[7:].strip()) if header.lower().startswith("bearer ") else None
    if user is None:
        response = error(401, "invalid_token", "The access token is missing, wrong, ran out, or was taken back")
        response["WWW-Authenticate"] = 'Bearer error="invalid_token"'
    else:
        paid = [p for p in services.purchases(user) if p.lasts]
        response = answer({
            "limit_bytes": services.to_bytes(services.limit_gigabytes(paid)), "free_bytes": services.to_bytes(services.free_gigabytes()), "url": _url(),
            "paid": [{**_sold(p.gigabytes), "cycle": p.order.cycle, "paid_until": p.order.paid_until.isoformat(), "renews": p.renews} for p in paid]})
    response["Cache-Control"] = "no-store"
    return response
