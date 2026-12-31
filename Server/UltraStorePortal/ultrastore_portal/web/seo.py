"""What a search engine is told about a page ({% load portal_seo %}): its one
address, and whether it belongs in an index at all. One place decides, and
every page has the answer from base.html.

    {% page_links %}   <link rel="canonical"> or <meta name="robots" content="noindex">, or neither
    {% ld data %}      structured data (schema.org), written so that no text in it can end the script

- **One address.** A public page is found under many: with an affiliate's
  `?ref=`, a sort order, `?genre=puzzle` for `/games/puzzle/`. The canonical
  link names the one that is meant, always under the store's root.
- **Not in an index**: what somebody searched or filtered (endless pages of
  what the lists already show), a list with nothing in it, an unlisted app,
  and the pages of one purchase. They are not in robots.txt: a crawler that
  may not read a page does not see that it asks to be left out.

A page that is in neither list below says nothing, as before.

Version: 0.1.0
"""

from __future__ import annotations

import json

from django import template
from django.conf import settings
from django.urls import NoReverseMatch, reverse
from django.utils.html import format_html
from django.utils.safestring import mark_safe

from ..shops import constants as shops

register = template.Library()

# The pages an index should have.
PUBLIC = {"store:home", "store:browse", "store:category", "store:games", "store:genre", "store:app", "store:app_reviews", "store:publisher", "store:terms",
          "shops:home", "shops:browse", "shops:genre", "shops:product", "shops:seller", "storage:home", "news:list", "news:post"}
# The pages of one purchase, one report, one review.
PRIVATE = {"store:buy", "store:report", "store:report_outcome", "store:review_write", "store:review_report",
           "shops:basket", "shops:checkout", "shops:checkout_done", "promote:why"}
# What a query may say without the page being another one. Anything else in
# PICKS picks from the list; what is in neither (a campaign's or an
# affiliate's mark) is not looked at.
PICKS = ("q", "price", "publisher", "os", "price_min", "price_max", "rating", "delivery", "condition", "kind", "category", "genre", "stars")


def _own_page(name: str, kwargs: dict, picks: dict) -> tuple[str, dict]:
    """The address of a list that is asked for by a parameter and has a page
    of its own - /apps/?category=office is /category/office/ - and what is
    left to pick."""
    left = dict(picks)
    if name == "store:browse" and "category" in left:
        return reverse("store:category", args=[left.pop("category")]), left
    if name == "store:category" and kwargs.get("category") == "games" and "genre" in left:
        return reverse("store:genre", args=[left.pop("genre")]), left
    if name in ("shops:browse", "shops:genre") and left.get("genre", "").lower() in shops.GENRE_NAMES[kwargs["shop"]]:
        return reverse("shops:genre", args=[kwargs["shop"], left.pop("genre").lower()]), left
    return "", left


def links(context) -> tuple[str, bool]:
    """(the canonical address or "", whether to stay out of the index)."""
    request = context.get("request")
    match = getattr(request, "resolver_match", None)
    if match is None:
        return "", False
    name = match.view_name
    if name in PRIVATE or name.startswith("pay:"):
        return "", True
    if name not in PUBLIC:
        return "", False
    app, page, count = context.get("app"), context.get("page"), context.get("count")
    if name in ("store:app", "store:app_reviews", "shops:product") and app is not None and app.visibility != "listed":
        return "", True
    paginator = getattr(page, "paginator", None)
    if count == 0 or paginator is not None and paginator.count == 0:
        return "", True
    try:
        address, left = _own_page(name, match.kwargs, {key: request.GET[key].strip() for key in PICKS if request.GET.get(key, "").strip()})
    except NoReverseMatch:   # a category no address can be made of is none of ours
        return "", True
    if left:
        return "", True
    address = settings.BASE_URL + (address or request.path)
    # Each page of a long list is its own: the second shows other apps than the first.
    return address + (f"?page={page.number}" if paginator is not None and page.number > 1 else ""), False


@register.simple_tag(takes_context=True)
def page_links(context) -> str:
    canonical, hidden = links(context)
    if hidden:
        return mark_safe('<meta name="robots" content="noindex">')
    return format_html('<link rel="canonical" href="{}">', canonical) if canonical else ""


@register.simple_tag
def ld(data) -> str:
    """A <script type="application/ld+json">: `<`, `>` and `&` as escapes, as
    Django's json_script writes them, so a review's text stays a text."""
    if not data:
        return ""
    text = json.dumps(data, ensure_ascii=False).translate({ord("<"): "\\u003C", ord(">"): "\\u003E", ord("&"): "\\u0026"})
    return mark_safe(f'<script type="application/ld+json">{text}</script>')


def website() -> dict:
    """The store itself: the name a result shows above the address."""
    return {"@context": "https://schema.org", "@type": "WebSite", "name": "UltraStore", "url": settings.BASE_URL + "/"}
