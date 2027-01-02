"""UltraAds as a JSON service, for a store's client (the native store, the
web store) that draws its own pages:

    POST /v1/promote/decide          {placement, count?, results?, context: {q, category, listing, os, country}, seen: [campaign ids], skip: [app ids], direct?}
                                     -> {ads: [{token, kind, id, name, label, payer: {id, name}, why: [...], why_url}]}
                                     `skip`: what a short list on the page shows already
                                     kind "app": the listing `id`, drawn as the client draws it. With "direct": true
                                     also kind "direct": its card is in `card` - {headline, text, domain, picture:
                                     {url, width, height}, open_url} - and a click opens `open_url`, which counts it
    POST /v1/promote/events          {events: [{token, type: shown | clicked | installed}]} -> {accepted}
    GET  /v1/promote/why/<token>     who paid, and what it matched
    GET  /v1/promote/library?q=&page=&per_page=   every advertisement that runs or ran in the last year, a page at a
                                     time: {count, page, pages, ads}
    POST /v1/promote/skrill/status   the payment provider's signed report on a top-up (form fields) -> OK

**The question "what goes here?" is asked without saying who asks.** A
request to decide that carries an Authorization header is refused, so that
no client sends its session along by habit, and nothing here reads a
session or a cookie. The answer depends on the page alone.
"""

from __future__ import annotations

import json

from django.conf import settings
from django.core.paginator import Paginator
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_GET, require_POST

from ..promote import decide as chooser
from ..promote import services
from ..promote.models import Campaign, Placement
from ..web.utils import client_address, too_many
from .views import answer, error


def _body(request):
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        return None
    return body if isinstance(body, dict) else None


def _text(value, limit: int = 120) -> str:
    return value.strip()[:limit] if isinstance(value, str) else ""


def _what(campaign: Campaign) -> dict:
    """What is advertised: a listing by its id, a direct ad by its website."""
    if campaign.is_direct:
        shown = campaign.direct.confirmed   # a changed one that waits is nobody's to read yet
        return {"kind": "direct", "id": campaign.direct.domain if shown else "", "name": campaign.direct.headline if shown else "A direct ad"}
    return {"kind": "app", "id": campaign.app.app_id, "name": campaign.app.name}


def _card(ad) -> dict:
    direct, url = ad.direct, ad.direct.picture.best(640)
    return {"headline": direct.headline, "text": direct.text, "domain": direct.domain,
            "picture": {"url": url if url.startswith("http") else settings.BASE_URL + url, "width": direct.picture.width, "height": direct.picture.height},
            "open_url": f"{settings.BASE_URL}/promote/go/{ad.token}/"}


@csrf_exempt
@require_POST
def decide(request):
    if request.headers.get("Authorization"):
        return error(400, "session_not_wanted", "Ask what goes in a placement without saying who you are")
    body = _body(request)
    if body is None or not _text(body.get("placement")):
        return error(400, "bad_request", "The body is a JSON object naming the placement")
    context = body.get("context") if isinstance(body.get("context"), dict) else {}
    count = body.get("count") if isinstance(body.get("count"), int) else None
    results = body.get("results") if isinstance(body.get("results"), int) else None
    seen = tuple(pk for pk in (body.get("seen") if isinstance(body.get("seen"), list) else []) if isinstance(pk, int))
    skip = tuple(_text(app) for app in (body.get("skip") if isinstance(body.get("skip"), list) else [])[:100])
    ads = chooser.decide(_text(body["placement"], 40), q=_text(context.get("q")), category=_text(context.get("category"), 32),
                         listing=_text(context.get("listing")), os=_text(context.get("os"), 16).lower(),
                         country=_text(context.get("country"), 2), seen=seen, skip=skip, count=count, results=results,
                         direct=body.get("direct") is True)
    return answer({"ads": [{
        "token": ad.token, **_what(ad.campaign), **({"card": _card(ad)} if ad.direct else {}), "campaign": ad.campaign.pk, "label": "Sponsored",
        "payer": {"id": ad.campaign.publisher.slug, "name": ad.campaign.publisher.name}, "why": ad.why,
        "why_url": f"{settings.BASE_URL}/promote/why/{ad.token}/",
    } for ad in ads]})


@csrf_exempt
@require_POST
def events(request):
    if too_many(request, "promote-events", 600, 600):
        return error(429, "too_many_requests", "Too many events from this address; try again later")
    body = _body(request)
    listed = body.get("events") if body else None
    if not isinstance(listed, list):
        return error(400, "bad_request", "The body is a JSON object with a list of events")
    accepted = 0
    for event in listed[:100]:
        if not isinstance(event, dict) or not isinstance(event.get("token"), str):
            continue
        kind, token = event.get("type"), event["token"]
        if kind == "shown":
            accepted += services.shown(token)
        elif kind == "clicked":
            accepted += services.clicked(token, address=client_address(request)) is not None
        elif kind == "installed":
            accepted += services.installed(token)
    return answer({"accepted": accepted})


@require_GET
def why(request, token: str):
    data = services.read_token(token, max_age=30 * 24 * 3600)
    campaign = Campaign.objects.select_related("app", "publisher", "direct").filter(pk=data["c"]).first() if data else None
    placement = Placement.objects.filter(key=data["p"]).first() if data else None
    if campaign is None or placement is None:
        return error(404, "no_such_ad", "No such advertisement")
    return answer({"label": "Sponsored", **_what(campaign),
                   "payer": {"id": campaign.publisher.slug, "name": campaign.publisher.name},
                   "placement": {"key": placement.key, "name": placement.name, "area": placement.area},
                   "why": chooser.explain(placement, data.get("w") or {}),
                   "used": "What was on the page. Nothing about you."})


@require_GET
def library(request):
    if not services.enabled():
        return answer({"ads": []})
    try:
        per_page = min(max(int(request.GET.get("per_page", "50")), 1), 100)
    except ValueError:
        per_page = 50
    page = Paginator(services.library(request.GET.get("q", "")), per_page).get_page(request.GET.get("page"))
    return answer({"count": page.paginator.count, "page": page.number, "pages": page.paginator.num_pages, "ads": [{
        **_what(row["campaign"]), "payer": {"id": row["publisher"].slug, "name": row["publisher"].name},
        "first_shown": row["first"].isoformat(), "last_shown": row["last"].isoformat(), "running": row["running"],
        "places": [place.key for place in row["places"]], "shown_for": row["shown_for"],
    } for row in services.library_rows(page.object_list)]})
