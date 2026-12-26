"""An affiliate's links, the colours of their QR codes and what a link to
each product pays: for the pages in the browser (web/affiliates.py) and for
the UltraAffiliates application (api/affiliates.py).

Version: 0.25.0
"""

from __future__ import annotations

import re
from urllib.parse import quote

from django.conf import settings
from django.db.models import Q

from ..store import constants
from ..store.models import App
from . import services
from .models import AffiliateProfile

LABEL = re.compile(r"[^A-Za-z0-9._-]+")   # a campaign's name in a link: what needs no escaping
QR_COLOURS = {"#000000": "Black", "#0f172a": "Ink", "#1d4ed8": "Blue", "#0f766e": "Teal", "#7c3aed": "Violet", "#b91c1c": "Red", "#b45309": "Amber", "#166534": "Green"}


def clean_label(text: str) -> str:
    """A campaign's name as a link carries it: letters, digits, dots,
    dashes and underscores, 32 at most; anything else becomes a dash."""
    return LABEL.sub("-", (text or "").strip()).strip("-")[:32]


def link(profile: AffiliateProfile, app: App | None = None, label: str = "") -> str:
    label = clean_label(label)
    return f"{settings.BASE_URL}/r/{profile.handle}/" + (f"{app.app_id}/" if app else "") + (f"?s={quote(label)}" if label else "")


def join_link(profile: AffiliateProfile) -> str:
    return f"{settings.BASE_URL}/affiliate/join/{profile.handle}/"


def qr_colour(value: str) -> str:
    """A colour for the code: one of the dark ones offered, else black. A
    light colour would not scan, so nothing else is taken."""
    value = (value or "").strip().lower()
    value = "#" + value if value and not value.startswith("#") else value
    return value if value in QR_COLOURS else "#000000"


def advertised():
    """What can be advertised: every paid app the store lists, and every
    paid product of its shops."""
    return (App.objects.public().filter(visibility="listed", kind__in=constants.SELLABLE_KINDS).exclude(lifecycle="withdrawn")
            .exclude(pricing_model="free").select_related("publisher", "product").order_by("name"))


def own_rates() -> dict[str, str]:
    """What the project's own software and hardware earn, where that is more
    than the base: 30 and 10."""
    if not settings.AFFILIATE_OWN_PUBLISHERS:
        return {}
    rates = {"software": settings.AFFILIATE_OWN_SOFTWARE_PERCENT, "hardware": settings.AFFILIATE_OWN_HARDWARE_PERCENT}
    return {name: format(rate.normalize(), "f") for name, rate in rates.items() if rate > settings.AFFILIATE_BASE_PERCENT}


def products(q: str = "", limit: int = 200) -> list[dict]:
    """The products with what a link to each pays, the best first."""
    apps = advertised()
    if q:
        apps = apps.filter(Q(name__icontains=q) | Q(summary__icontains=q) | Q(publisher__name__icontains=q) | Q(category__iexact=q))
    rows = []
    for app in apps[:limit]:
        base, boost = services.percent_for(app)
        rows.append({"app": app, "base": base, "boost": boost, "total": format((base + boost).normalize(), "f")})
    rows.sort(key=lambda row: (-(row["base"] + row["boost"]), row["app"].name.lower()))
    return rows
