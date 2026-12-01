"""UltraAffiliates as a JSON service, for the native store:

    POST /v1/affiliates/click   {handle, app?, s?}  ->  {token, handle, app, days}

The native store registers `ultrastore://r/<handle>[/<app>][?s=<campaign>]`
beside its `ultrastore://code/` links. Following one is a click on the
affiliate's link, as a browser's `/r/<handle>/<app>/` would be, recorded
here on the store's behalf; the token comes back and the store keeps it
for `days` (the days a link counts), to send as `ref` with the checkout of
that app and as `via` with any checkout, exactly as the web buy page does
(Apps/UltraStore/core/Purchase.cpp). An unknown affiliate or app is a 404,
and nothing is recorded; while the programme is switched off, every call
is a 404.

Version: 0.13.0
"""

from __future__ import annotations

import json

from django.conf import settings
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_POST

from ..affiliates import services
from ..web.utils import too_many
from .views import answer, error


@csrf_exempt
@require_POST
def click(request):
    if not services.enabled():
        return error(404, "not_found", "The affiliate programme is not switched on")
    if too_many(request, "affiliate-click-api", 60, 3600):
        return error(429, "too_many_requests", "Too many links from this address; try again later")
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        body = None
    handle = str(body.get("handle") or "").strip() if isinstance(body, dict) else ""
    if not handle:
        return error(400, "bad_request", "The body is a JSON object naming the affiliate (handle), and the app if the link is to one")
    app_id = str(body.get("app") or "").strip()
    recorded = services.click_from_client(handle, app_id, str(body.get("s") or ""))
    if recorded is None:
        return error(404, "not_found", "No active affiliate of that name, or no such app")
    return answer({"token": recorded.token, "handle": recorded.affiliate.handle, "app": recorded.app.app_id if recorded.app_id else "",
                   "days": settings.AFFILIATE_LINK_DAYS})
