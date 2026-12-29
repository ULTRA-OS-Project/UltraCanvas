"""The two invitations in a shop's pages ({% load portal_take_part %}),
kept apart because they are two offers:

- **Publish or sell here**: a dashed card in the shop's own colour, worded
  for what that shop takes in - the last card of a list, and a panel at the
  foot of the front page. Always there: it is the store's own, not an
  advertisement's.
- **Advertise with UltraAds**: a solid, neutral one, the same in every
  shop, for somebody who need not sell anything here - a card where a place
  on the front page is open, a strip under a list, and the panel beside the
  other one. Only while advertising is switched on, and with a price only
  where the operator opened a place.

    {% publish_card "market" page=page %}        the last card of a list; page: the list's, for how long it is
    {% open_place "market" "home" ads as place %} the placement when one of its places is open
    {% advertise_card place %}                   "Your ad here"
    {% advertise_strip "market" "home" %}        "Be seen in Home and kitchen"
    {% take_part "market" %}                     both panels
    {% direct_card ad %}                         a direct ad's own card (promote/models.py DirectAd)

Version: 0.1.0
"""

from __future__ import annotations

from urllib.parse import urlencode

from django import template
from django.conf import settings
from django.urls import reverse

from ..promote import decide, direct
from ..promote.models import AREA_NAMES
from ..promote.services import enabled
from ..shops import constants as shops_constants

register = template.Library()

# The placement behind each kind of page, by shop: the app store's and the
# games shop's beside the shops' own (shops/constants.py).
PLACES = {"store": {"home": "store-home", "category": "store-category"}, "games": {"home": "games-home", "category": "games-genre"},
          **shops_constants.PLACEMENTS}

# A list's last card invites to publish while the list is short: one of
# three pages says by itself that others do.
SHORT_LISTS = 3

# A shop inside a sentence.
IN_WORDS = {"store": "the app store", "games": "the games shop", "market": "the marketplace", "trade": "B2B trade", "video": "the video shop",
            "music": "the music shop", "books": "the book shop"}

FREE = "Opening a publisher account is free"
REVIEWED = "Every release is reviewed before it goes live"
CHECKED = "The operator looks at every new publisher"

PUBLISH = {
    "store": {
        "title": "Publish your app", "line": "For Linux, Windows and macOS. Every release is reviewed before it goes live.", "button": "Publish an app",
        "text": "Your app in the store, with its own page, updates and payments.", "facts": [FREE, REVIEWED, "Free or paid, at the price you set"],
        "to": ("console:app_new", {})},
    "games": {
        "title": "Publish your game", "line": "With its genre, players, PEGI rating and a free demo if you have one.", "button": "Publish a game",
        "text": "Your game in the games shop, with its genre, its rating and its own page.", "facts": [FREE, REVIEWED, "Free, paid, or a demo that buying unlocks"],
        "to": ("console:app_new", {"category": "games"})},
    "market": {
        "title": "Sell your products", "line": "You set the price, the delivery and the return window.", "button": "Open a shop",
        "text": "Your goods beside those of other sellers, in one basket.", "facts": [FREE, CHECKED, "You set the price, the delivery and the return window"],
        "to": ("console:product_new", {"kind": "goods"})},
    "trade": {
        "title": "Become a supplier", "line": "Prices by quantity, minimum orders, samples and quote requests.", "button": "Become a supplier",
        "text": "Your offers for companies, with the terms trade needs.", "facts": [FREE, CHECKED, "Prices by quantity, minimum orders and samples", "You answer requests for a quote in the console"],
        "to": ("console:product_new", {"kind": "offer"})},
    "video": {
        "title": "Publish your videos", "line": "Free or paid, with chapters and the licence you choose.", "button": "Open a channel",
        "text": "Your channel, free or paid, and nothing plays before your video.", "facts": [FREE, CHECKED, "Chapters, a sample and the licence you choose"],
        "to": ("console:product_new", {"kind": "video"})},
    "music": {
        "title": "Release your music", "line": "Albums and podcasts, with a sample everyone can hear.", "button": "Release music",
        "text": "Your albums and podcasts, bought to keep.", "facts": [FREE, CHECKED, "A sample everyone can hear before they buy"],
        "to": ("console:product_new", {"kind": "album"})},
    "books": {
        "title": "Publish your book", "line": "E-books and audiobooks, with a sample for every reader.", "button": "Publish a book",
        "text": "Your e-book, your audiobook, or both editions of one title.", "facts": [FREE, CHECKED, "A sample every reader may open"],
        "to": ("console:product_new", {"kind": "ebook"})},
}


def publish_offer(shop: str) -> dict:
    """The words of a shop's invitation to publish, and where it leads: the
    console's own form, which asks who is not a publisher yet to become
    one first."""
    offer = PUBLISH[shop]
    name, query = offer["to"]
    return {**offer, "shop": shop, "url": reverse(name) + ("?" + urlencode(query) if query else "")}


def advertise_url(shop: str = "", category: str = "") -> str:
    """The form of a direct ad, with the shop it was opened from ticked -
    and, from a list, that list."""
    query = {key: value for key, value in (("shop", shop), ("list", category)) if value}
    return reverse("promote:advertise") + ("?" + urlencode(query) if query else "")


@register.inclusion_tag("take_part/publish_card.html")
def publish_card(shop: str, page=None, q: str = "") -> dict:
    """The last card of a list. Not among the results of a search, where
    somebody looks for one thing, and not in a list that is long."""
    if q or (page is not None and (page.has_next() or page.paginator.num_pages >= SHORT_LISTS)):
        return {}
    return {"offer": publish_offer(shop)}


@register.simple_tag
def open_place(shop: str, page: str, ads=()):
    """The placement of this page, when one of its places is not taken by
    an advertisement; None otherwise."""
    return decide.open_place(PLACES[shop][page], len(ads or ()))


@register.inclusion_tag("take_part/advertise_card.html")
def advertise_card(place) -> dict:
    return {"place": place, "currency": settings.PROMOTE_CURRENCY, "url": advertise_url(place.area) if place else ""}


@register.inclusion_tag("take_part/advertise_strip.html")
def advertise_strip(shop: str, category: str = "", q: str = "") -> dict:
    """Under a list, whether or not its places are taken: the next one to
    bid may take one. Not under a search's results, where a direct ad does
    not appear."""
    place = None if q else decide.open_place(PLACES[shop]["category"])
    return {"place": place, "currency": settings.PROMOTE_CURRENCY, "name": decide.list_names(shop).get(category) or AREA_NAMES[shop], "url": advertise_url(shop, category)}


@register.inclusion_tag("take_part/both.html")
def take_part(shop: str) -> dict:
    """The two panels at the foot of a front page."""
    on = enabled()
    return {"offer": publish_offer(shop), "advertise": on, "shop_name": IN_WORDS[shop] if on and direct.places((shop,)) else "",
            "url": advertise_url(shop) if on else ""}


@register.inclusion_tag("take_part/direct_card.html")
def direct_card(ad, href: str = "", preview: bool = False) -> dict:
    """A direct ad's own card: the picture, the headline, the line and
    where it leads. Without `href` it is a picture of the card, for the
    form and the operator."""
    return {"ad": ad, "href": href, "preview": preview}
