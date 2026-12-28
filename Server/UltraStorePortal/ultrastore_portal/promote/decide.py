"""Which advertisement goes where.

An advertisement is chosen from **what is on the page** - the placement,
the search words, the category, the listing being looked at, the system the
store runs on - and from nothing about who is looking: this module is never
handed a request, a session or an account, so it could not use one.

For a placement, each time:

1. **Who may.** A campaign that runs, ticked this placement, promotes a
   listing that is public - or is a direct ad the operator confirmed
   (direct.py), on a front page and in a list only - has budget left today
   and a balance.
2. **Is it relevant.** In a search, the listing must answer the search by
   the store's own rule (every word found in it) - or, when the campaign
   chose its own search words, one of them must match the search and the
   listing must still hold a fair share of what was searched (the relevance
   floor); a search the campaign excludes is never its. In a category, be of
   the category - a direct ad, have chosen the list, or all of that shop's;
   beside a listing, be of its category and not be it. Below that an
   advertisement is not shown at any price.
3. **Rank.** The offer times a quality figure: how often this listing was
   clicked in this placement, against a modest prior, so that a new
   campaign is neither favoured nor buried.
4. **Price.** The winner pays what it took to stay ahead of the next one
   (of another publisher: one's own campaigns never bid against each
   other), never more than it offered and never less than the placement's
   floor, which the operator sets. With one advertiser that is the floor - a price
   list; with several it is an auction.

The shop's own results and their order are made first, elsewhere
(store/queries.py), and are not touched: money moves no listing in them.

Version: 0.8.0 - a product's advertisement only once confirmed
Version: 0.7.0 - direct ads; the games shop's genres; open_place
Version: 0.6.0 - a campaign's own search words and exclusions, the
                 relevance floor, an offer per place, the policy
Version: 0.5.0
"""

from __future__ import annotations

import datetime as dt
from dataclasses import dataclass
from decimal import Decimal

from django.db.models import Q, Sum
from django.utils import timezone

from ..store import constants
from ..store.models import App, Publisher, Release
from . import services
from .models import GAMES_AREA, Balance, Campaign, DayCount, DirectAd, Placement, PolicyAcceptance, PolicyVersion, area_of, areas_of, genre_of

PRIOR_CLICKS, PRIOR_SHOWN = Decimal(1), Decimal(50)   # two clicks in a hundred, until the campaign has numbers of its own
QUALITY_DAYS = 30


@dataclass
class Ad:
    campaign: Campaign
    placement: Placement
    price: Decimal
    token: str
    why: list[str]

    @property
    def app(self) -> App | None:
        """The listing whose card it is; None: a direct ad's own card."""
        return self.campaign.app

    @property
    def direct(self) -> DirectAd | None:
        return self.campaign.direct if self.campaign.is_direct else None


def allowed(placement: Placement, results: int | None, count: int | None = None) -> int:
    """How many advertisements a page may carry in this placement: its own
    slots, what was asked for, and one for so many results - none on a page
    with no results at all."""
    slots = placement.slots if count is None else min(placement.slots, max(count, 0))
    if results is None:
        return slots
    if results <= 0:
        return 0
    return min(slots, max(1, results // max(1, int(services.number("results_per_ad")))))


def _creator(app: App) -> str:
    """A product's brand, artist, author or channel (shops/): part of what
    its shop's search looks through."""
    product = getattr(app, "product", None) if app.kind not in ("app", "runtime", "library") else None
    return product.creator if product is not None else ""


def _genre_name(app: App) -> str:
    if app.kind in ("app", "runtime", "library"):
        return app.category_name
    product = getattr(app, "product", None)
    return product.genre_name if product is not None else ""


def _matches(app: App, words: list[str]) -> bool:
    """The store's own search rule (store/queries.py; a shop's in
    web/shops.py): every word is in the name, the summary, the tags, the
    id, the creator or the publisher's name."""
    haystack = " ".join([app.name, app.summary, app.tags, app.app_id, _creator(app), app.publisher.name]).lower()
    return all(word in haystack for word in words)


def _holds_enough(app: App, words: list[str], floor: Decimal) -> bool:
    """The relevance floor for a search word of the campaign's choosing:
    the listing - its name, summary, tags, description, category - holds
    at least this share of the words searched, and at least one. A photo
    editor that bids on "spreadsheet" is not shown for it at any price."""
    haystack = " ".join([app.name, app.summary, app.tags, app.description, _genre_name(app), _creator(app), app.publisher.name]).lower()
    held = sum(1 for word in words if word in haystack)
    return held >= 1 and held * 100 >= floor * len(words)


def _in_search(campaign: Campaign, app: App, words: list[str], floor: Decimal) -> bool:
    keywords = list(campaign.keywords.all())
    if any(k.negative and k.matches(words) for k in keywords):
        return False
    chosen = [k for k in keywords if not k.negative]
    if chosen:
        return any(k.matches(words) for k in chosen) and _holds_enough(app, words, floor)
    return _matches(app, words)


def _why(placement: Placement, q: str, category_name: str, beside: App | None) -> tuple[dict, list[str]]:
    if placement.page == Placement.SEARCH:
        return {"q": q[:80]}, [f"It matches your search for \"{q[:80]}\"."]
    if placement.page == Placement.CATEGORY:
        return {"cat": category_name}, [f"You are looking at the category {category_name}."]
    if placement.page == Placement.DETAIL and beside is not None:
        return {"beside": beside.name}, [f"It is in the same category as {beside.name}, which you are looking at."]
    return {}, ["It is shown on this page to everyone who opens it."]


def list_names(area: str) -> dict[str, str]:
    """The lists of a shop, by id: the app store's categories, the games'
    genres, a shop's departments, categories, topics or genres (shops/)."""
    from ..shops import constants as shops
    if area == GAMES_AREA:
        return constants.GENRE_NAMES
    return shops.GENRE_NAMES.get(area, constants.CATEGORY_NAMES)


def explain(placement: Placement, why: dict) -> list[str]:
    """The same sentences, from what a token carries."""
    if why.get("q"):
        return [f"It matched a search for \"{why['q']}\"."]
    if why.get("cat"):
        return [f"It was shown in the category {why['cat']}."]
    if why.get("beside"):
        return [f"It is in the same category as {why['beside']}, the app it was shown beside."]
    return ["It was shown on that page to everyone who opened it."]


def decide(placement_key: str, *, q: str = "", category: str = "", listing: str = "", os: str = "", country: str = "",
           seen: tuple = (), skip: tuple = (), count: int | None = None, results: int | None = None, direct: bool = True,
           now: dt.datetime | None = None) -> list[Ad]:
    """The advertisements for one placement, best first. `results` is how
    many unpaid results the page has (a list, a search); `seen` the
    campaigns the device says have had their share; `listing` the app a
    detail page is about; `skip` the listings (app ids) not to advertise on
    this page - the ones a short list already shows; `direct` whether the
    page can draw a direct ad's card."""
    if not services.enabled():
        return []
    placement = Placement.objects.filter(key=placement_key, state=Placement.OPEN).first()
    if placement is None:
        return []
    room = allowed(placement, results, count)
    if room <= 0:
        return []
    now = now or timezone.now()
    today = timezone.localdate(now)
    q = services.normalise(q)
    words = q.split()
    if placement.page == Placement.SEARCH and not words:
        return []
    category_name = list_names(placement.area).get(category, "")
    if placement.page == Placement.CATEGORY and not category_name:
        return []
    beside = None
    if placement.page == Placement.DETAIL:
        beside = App.objects.filter(app_id=listing).select_related("publisher").first()
        if beside is None or not genre_of(beside) or area_of(beside) != placement.area:
            return []

    # What may be advertised: a listed app, or a shop's live product - each in its own shop only.
    on_sale = App.objects.public().filter(visibility="listed", kind__in=constants.SELLABLE_KINDS).exclude(lifecycle="withdrawn")
    what = Q(app__in=on_sale) & (~Q(app__kind__in=constants.PRODUCTS) | Q(review__state=DirectAd.CONFIRMED))   # a product's, once the operator confirmed it
    if direct and placement.page in (Placement.HOME, Placement.CATEGORY):
        what |= Q(app__isnull=True, direct__state=DirectAd.CONFIRMED, publisher__state__in=Publisher.ADVERTISING)
    campaigns = (Campaign.objects.filter(what, state=Campaign.ACTIVE, stopped=False, placements=placement, starts__lte=today)
                 .filter(Q(ends__isnull=True) | Q(ends__gte=today))
                 .exclude(pk__in=[pk for pk in seen if isinstance(pk, int)][:200])
                 .select_related("app__publisher", "app__product", "publisher", "direct", "review").prefetch_related("app__releases__packages", "keywords", "bids"))
    policy = PolicyVersion.current()
    on_policy = set(PolicyAcceptance.objects.filter(version=policy.version).values_list("publisher_id", flat=True)) if policy else None
    floor_share = services.number("relevance_floor")
    eligible = []
    for campaign in campaigns[:500]:
        if on_policy is not None and campaign.publisher_id not in on_policy:
            continue   # the advertising policy in force is not accepted
        if campaign.total_budget is not None and campaign.spent >= campaign.total_budget:
            continue
        if campaign.is_direct:
            if placement.page == Placement.HOME or campaign.direct.in_list(placement.area, category):
                eligible.append(campaign)
            continue
        app = campaign.app
        if campaign.of_a_product and not campaign.review.confirmed:
            continue   # its card is not the one the operator confirmed
        if placement.area not in areas_of(app):
            continue   # an advertisement stays in the shop its listing is sold in
        if placement.page == Placement.SEARCH and not _in_search(campaign, app, words, floor_share):
            continue
        if placement.page == Placement.CATEGORY and genre_of(app, placement.area) != category:
            continue
        if beside is not None and (app.pk == beside.pk or genre_of(app) != genre_of(beside)):
            continue
        if app.app_id in skip:
            continue
        if os and app.kind == "app" and not any(p.os == os for r in app.releases.all() if r.state == Release.PUBLISHED for p in r.packages.all()):
            continue
        eligible.append(campaign)
    if not eligible:
        return []

    ids = [campaign.pk for campaign in eligible]
    balances = dict(Balance.objects.filter(publisher__in={c.publisher_id for c in eligible}).values_list("publisher_id", "amount"))
    spent_today = dict(DayCount.objects.filter(campaign__in=ids, day=today).values("campaign").annotate(s=Sum("spent")).values_list("campaign", "s"))
    since = today - dt.timedelta(days=QUALITY_DAYS)
    history = {row["campaign"]: row for row in DayCount.objects.filter(campaign__in=ids, placement=placement, day__gte=since)
               .values("campaign").annotate(shown=Sum("shown"), clicks=Sum("clicks"))}
    paced = services.setting("pacing") == "1"
    part_of_day = Decimal(now.hour * 3600 + now.minute * 60 + now.second) / Decimal(86400)
    auto = placement.floor * services.number("auto_factor")

    ranked = []
    for campaign in eligible:
        balance = balances.get(campaign.publisher_id, Decimal(0))
        own = next((bid.max_click for bid in campaign.bids.all() if bid.placement_id == placement.pk), None)
        offer = own if own is not None else campaign.max_click if campaign.max_click is not None else auto
        if offer < placement.floor or balance < placement.floor:
            continue
        so_far = spent_today.get(campaign.pk) or Decimal(0)
        budget = campaign.daily_budget
        if paced:   # a day's budget is spread over the day, a little ahead of the clock
            budget = min(budget, campaign.daily_budget * min(Decimal(1), part_of_day + Decimal("0.1")))
        if so_far + placement.floor > budget:
            continue
        past = history.get(campaign.pk, {})
        quality = (Decimal(past.get("clicks") or 0) + PRIOR_CLICKS) / (Decimal(past.get("shown") or 0) + PRIOR_SHOWN)
        ranked.append((offer * quality, quality, offer, min(balance, budget - so_far), campaign))
    ranked.sort(key=lambda row: (row[0], row[4].pk), reverse=True)

    chosen, taken = [], set()
    for row in ranked:   # one advertisement per listing on a page, one direct ad per advertiser
        what = ("direct", row[4].publisher_id) if row[4].is_direct else ("app", row[4].app_id)
        if what not in taken:
            taken.add(what)
            chosen.append(row)
    ads = []
    for index, (rank, quality, offer, limit, campaign) in enumerate(chosen[:room]):
        price = placement.floor
        # What it took to stay ahead of the next one - the next one of
        # another publisher: nobody's two campaigns bid against each other.
        below = next((row for row in chosen[index + 1:] if row[4].publisher_id != campaign.publisher_id), None)
        if below is not None:
            price = max(price, services.cents_up(below[0] / quality) + services.CENT)
        price = min(price, offer, limit)
        token_why, sentences = _why(placement, q, category_name, beside)
        ads.append(Ad(campaign, placement, price, services.make_token(campaign, placement, price, country[:2].upper(), token_why), sentences))
    return ads


def open_place(placement_key: str, taken: int = 0) -> Placement | None:
    """The placement, when a page may invite somebody to take a place in
    it: it is open, and not all of its places are taken."""
    if not services.enabled():
        return None
    placement = Placement.objects.filter(key=placement_key, state=Placement.OPEN).first()
    return placement if placement is not None and taken < placement.slots else None


def for_page(placement_key: str, **context) -> list[Ad]:
    """The advertisements for a page the portal draws itself, each counted
    as shown - the page is the showing."""
    ads = decide(placement_key, **context)
    for ad in ads:
        services.shown(ad.token)
    return ads
