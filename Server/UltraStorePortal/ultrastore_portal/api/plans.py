"""What can be subscribed to, for an application to show:

    GET /v1/plans   {currency, url, plans: [{product, plan, name, summary, monthly?, yearly?, per_seat, vat_included, grants}]}

Every service's plans in one list, the cloud storage's offers first
(plans/services.py, `catalogue`). It is empty while the store cannot sell and
until the operator offers something. The prices are what a person pays, the
VAT of their country included; `grants` is what a plan allows, by the names
of plans/registry.py - an application passes over one it does not know.

Bought is on the store's page: `url`, or one plan's own,
`<url><product>/<plan>/monthly/` (or `yearly/`); the cloud storage has
`/storage/<GB>/monthly/`. So each plan carries its addresses, `buy`.
"""

from __future__ import annotations

from django.urls import reverse
from django.views.decorators.http import require_GET

from ..identity import hosts
from ..plans import services
from .views import answer


@require_GET
def plans(request):
    root = hosts.store_root()
    return answer({"currency": services.currency(), "url": root + reverse("plans:home"),
                   "plans": [{**{key: value for key, value in plan.items() if key != "pages"}, "per_seat": False, "vat_included": True,
                              "buy": {pricing: root + page for pricing, page in plan["pages"].items()}} for plan in services.catalogue()]})
