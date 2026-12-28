"""Direct ads: an advertisement that promotes no listing. Its advertiser
needs no shop here - a name and an address are enough - and brings the
picture, the headline, a line of text and where it leads: a website, or a
page in one of the shops.

What a listing's own advertisement does not need, this one does:

- **Somebody looks first.** A listing was looked at when it came into the
  store; nobody has looked at this. It waits until the operator confirms
  it (*Ads to confirm*), and what was confirmed is what is shown: a changed
  picture, headline, text or address, or one more shop, waits again. The
  operator can also ask for a change, or refuse it, with the reason.
- **Then it runs by itself**: from the day it starts, while there is a
  balance, in the shops it is ticked for. A budget, a day, a price per
  place change without another look.
- **On the front pages' Sponsored rows and at the top of the lists**, and
  nowhere else: not among a search's results and not beside a listing,
  where an advertisement has to answer what the page is about and this one
  has no listing to answer with.
- **The store never opens the address.** Whether a page is what it says is
  a person's to judge, in their own browser; a server that fetches what a
  stranger typed fetches from inside its own network.

Everything else is a campaign's: the balance, the auction, the marks, the
reports, the library (services.py, decide.py).

Version: 0.1.0
"""

from __future__ import annotations

import ipaddress
import re
import secrets
from decimal import Decimal
from urllib.parse import urlsplit

from django.conf import settings
from django.core.exceptions import ValidationError
from django.core.validators import URLValidator
from django.db import transaction
from django.utils import timezone
from django.utils.text import slugify

from ..store.models import Publisher, PublisherMember
from ..store.services import audit, membership_of, notify
from . import services
from .models import AREA_NAMES, AREAS, Campaign, DirectAd, Placement
from .services import Refused

PAGES = (Placement.HOME, Placement.CATEGORY)   # where a direct ad may be
SHAPE = Decimal(DirectAd.WIDTH) / Decimal(DirectAd.HEIGHT)
SHAPE_OFF = Decimal("0.05")                    # how far off the shape a picture may be: the card trims that much
WAITING_AT_MOST = 20                           # of one advertiser, so that nobody fills the queue

# A price, a discount or a rating in a headline: the page it leads to
# changes, and the headline that was confirmed does not. "100 % cotton" is
# neither.
PRICE = re.compile(r"[€$£¥★☆]|\b\d+([.,]\d+)?\s*(eur|euros?|usd|dollars?|gbp|chf)\b|\b(eur|usd|gbp|chf)\s*\d|"
                   r"(?<!\d)[-\u2212\u2013]\s*\d+\s*%|\d\s*%\s*(off|less|discount|cheaper)\b|\bhalf price\b|"
                   r"\b\d([.,]\d)?\s*(/|out of)\s*(5|10)\b|\b\d([.,]\d)?[\s-]*stars?\b", re.IGNORECASE)


# --------------------------------------------------------------- the content

def price_in(headline: str) -> str:
    """What in a headline is a price or a rating; "" when nothing is."""
    found = PRICE.search(headline or "")
    return found.group(0).strip() if found else ""


def check_link(link: str) -> str:
    """The address a direct ad may lead to: https, a public host by its
    name, and nothing in it that makes one address look like another."""
    link = (link or "").strip()
    try:
        parts = urlsplit(link)
        host, port = (parts.hostname or "").rstrip("."), parts.port
    except ValueError:
        raise Refused("That is not an address of a page.") from None
    if parts.scheme != "https":
        raise Refused("The address starts with https://.")
    if parts.username or parts.password or "@" in parts.netloc:
        raise Refused("An address with a name before the @ hides where it leads.")
    if port not in (None, 443):
        raise Refused("The address names no port.")
    try:
        ipaddress.ip_address(host.strip("[]"))
    except ValueError:
        pass
    else:
        raise Refused("The address names a website, not a number.")
    if "." not in host or host.endswith((".local", ".internal", ".localhost", ".onion", ".invalid", ".test")):
        raise Refused("The address is a website everybody can open.")
    try:
        URLValidator(schemes=["https"])(link)
    except ValidationError:
        raise Refused("That is not an address of a page.") from None
    return link


def check_picture_size(width: int, height: int) -> None:
    if width < DirectAd.WIDTH or height < DirectAd.HEIGHT:
        raise Refused(f"The picture is {width} x {height}. It is {DirectAd.WIDTH} x {DirectAd.HEIGHT} at the least.")
    if abs(Decimal(width) / Decimal(height) - SHAPE) > SHAPE * SHAPE_OFF:
        raise Refused(f"The picture is {width} x {height}, which is another shape. {DirectAd.WIDTH} x {DirectAd.HEIGHT} is "
                      f"{SHAPE:.2f} times as wide as it is high; this one is {Decimal(width) / Decimal(height):.2f} times.")


def own_domain(ad: DirectAd) -> bool | None:
    """Whether it leads to the website its advertiser gave, or a part of
    it; None when they gave none."""
    website = (urlsplit(ad.campaign.publisher.website or "").hostname or "").removeprefix("www.").rstrip(".")
    if not website:
        return None
    return ad.domain == website or ad.domain.endswith("." + website)


def inside(ad: DirectAd) -> bool:
    """Whether it leads to a page in one of the shops."""
    return urlsplit(ad.link).hostname == urlsplit(settings.BASE_URL).hostname


# ------------------------------------------------------------------ the places

def places(areas=None) -> list[Placement]:
    """The open places a direct ad may take, of the shops asked for."""
    rows = [p for p in Placement.objects.filter(state=Placement.OPEN, page__in=PAGES) if p.has_page]
    return rows if areas is None else [p for p in rows if p.area in areas]


def shops() -> list[dict]:
    """Every shop as the form and the price list show it: what its front
    page and its lists cost, or that it is not open."""
    from .decide import list_names
    open_, out = places(), []
    for area, name in AREAS:
        rows = [p for p in open_ if p.area == area]
        out.append({"area": area, "name": name, "open": bool(rows), "home": next((p for p in rows if p.page == Placement.HOME), None),
                    "list": next((p for p in rows if p.page == Placement.CATEGORY), None), "lists": list(list_names(area).items())})
    return out


# -------------------------------------------------------------- the advertiser

def _free_slug(name: str) -> str:
    base = slugify(name)[:50].strip("-") or "advertiser"
    if not Publisher.objects.filter(slug=base).exists():
        return base
    while True:
        slug = f"{base}-{secrets.token_hex(3)}"
        if not Publisher.objects.filter(slug=slug).exists():
            return slug


@transaction.atomic
def advertiser_for(user, *, name: str, website: str, email: str) -> Publisher:
    """The account a person without a shop advertises with. It is in good
    standing at once - each of its advertisements is looked at - and opens
    none of a publisher's pages."""
    if membership_of(user) is not None:
        raise Refused("This account already has a publisher.")
    made = Publisher.objects.create(slug=_free_slug(name), name=name, website=website, support_email=email, state=Publisher.APPROVED, advertiser_only=True)
    PublisherMember.objects.create(publisher=made, user=user, role=PublisherMember.OWNER)
    audit(user, "advertiser.add", "publisher", made.slug, name=name, website=website)
    return made


# ------------------------------------------------------------ sent and decided

@transaction.atomic
def save(campaign: Campaign, ad: DirectAd, areas: list[str], actor) -> DirectAd:
    """A direct ad made or changed by its advertiser. One the operator has
    not seen in this form waits for them; the budget, the days and fewer
    shops change without."""
    publisher = campaign.publisher
    if not publisher.may_advertise:
        raise Refused("This account cannot advertise now.")
    before = DirectAd.objects.select_for_update().get(pk=ad.pk) if ad.pk else None
    if before is not None and before.state == DirectAd.REFUSED:
        raise Refused("This one was not accepted. Send a new one.")
    if before is None and DirectAd.objects.filter(campaign__publisher=publisher, state=DirectAd.WAITING).count() >= WAITING_AT_MOST:
        raise Refused(f"{WAITING_AT_MOST} of your ads wait for the store already.")
    if found := price_in(ad.headline):
        raise Refused(f"A headline names no price and no rating (\"{found}\"): the page it leads to does.")
    ad.link = check_link(ad.link)
    # A place that closed since stays with an ad that had it: it is shown
    # there again when it opens.
    chosen = {p.pk: p for p in places(areas)}
    kept = [p for p in campaign.placements.all() if p.area in areas] if campaign.pk else []
    held = {p.area for p in [*chosen.values(), *kept]}
    areas = [area for area in areas if area in held]
    services.check_campaign(publisher, list(chosen.values()), campaign.daily_budget, campaign.max_click)
    ad.lists = {area: sorted(set(ad.lists[area])) for area in areas if ad.lists.get(area)}

    new = before is None
    ad.state, ad.message, ad.shops_confirmed = (DirectAd.WAITING, "", []) if new else (before.state, before.message, before.shops_confirmed)
    looks_new = new or any(getattr(before, name) != getattr(ad, name) for name in ("headline", "text", "link")) or before.image.name != ad.image.name
    if ad.state != DirectAd.CONFIRMED or looks_new or set(areas) - set(ad.shops_confirmed):
        ad.state, ad.message, ad.sent_at = DirectAd.WAITING, "", timezone.now()

    campaign.app, campaign.name = None, ad.headline
    campaign.save()
    campaign.placements.set({**chosen, **{p.pk: p for p in kept}}.values())
    ad.campaign = campaign   # with its number: the picture's folder is named after it
    ad.save()
    audit(actor, "promote.direct.add" if new else "promote.direct.change", "campaign", str(campaign.pk), headline=ad.headline, link=ad.link,
          shops=list(areas), daily=services.money(campaign.daily_budget), waits=ad.state == DirectAd.WAITING)
    return ad


CONFIRM, ASK, REFUSE = "confirm", "change", "refuse"


@transaction.atomic
def decide(ad: DirectAd, actor, action: str, message: str = "", version: str = "") -> DirectAd:
    """The operator's decision on a direct ad that waits. `version` is what
    was on the page they decided from: changed since, it is not decided."""
    ad = DirectAd.objects.select_for_update().select_related("campaign__publisher").get(pk=ad.pk)
    message = message.strip()
    if ad.state != DirectAd.WAITING:
        raise Refused(f"This one is decided: {ad.get_state_display().lower()}.")
    if version != ad.version:
        raise Refused("The advertiser changed it since you opened this page. Look at it again.")
    if action not in (CONFIRM, ASK, REFUSE):
        raise Refused("Confirm it, ask for a change, or refuse it.")
    if action != CONFIRM and not message:
        raise Refused("Say what to change, or why not: the advertiser reads it.")
    campaign, publisher = ad.campaign, ad.campaign.publisher
    ad.state = {CONFIRM: DirectAd.CONFIRMED, ASK: DirectAd.CHANGE, REFUSE: DirectAd.REFUSED}[action]
    ad.message, ad.decided_by, ad.decided_at = message, actor if getattr(actor, "pk", None) else None, timezone.now()
    if action == CONFIRM:
        ad.shops_confirmed = ad.shops
    ad.save()
    if action == REFUSE and campaign.state != Campaign.ENDED:
        campaign.state, campaign.ended_at = Campaign.ENDED, timezone.now()
        campaign.save(update_fields=["state", "ended_at", "updated"])
    audit(actor, f"promote.direct.{action}", "campaign", str(campaign.pk), headline=ad.headline, link=ad.link, shops=ad.shops, message=message)
    subject, text = _mail(ad, action)
    page = f"{settings.BASE_URL}/promote/campaigns/{campaign.pk}/"
    transaction.on_commit(lambda: notify(publisher, subject, "\n\n".join(filter(None, (text, message, page)))))
    return ad


def _mail(ad: DirectAd, action: str) -> tuple[str, str]:
    campaign = ad.campaign
    if action == CONFIRM:
        shops = ", ".join(ad.shop_names)
        when = f"from {campaign.starts:%Y-%m-%d}" if campaign.starts > timezone.localdate() else "from now on"
        text = f"\"{ad.headline}\" is confirmed. It appears by itself {when}, in: {shops}."
        if services.balance_of(campaign.publisher).amount <= 0:
            text += " Your advertising balance is empty: it appears as soon as there is one."
        return "your ad is confirmed", text
    if action == ASK:
        return "your ad needs a change", f"\"{ad.headline}\" is not shown yet. Change it and send it again:"
    return "your ad was not accepted", f"\"{ad.headline}\" will not be shown, and nothing was charged for it:"


def waiting():
    """The queue, the longest waiting first."""
    return (DirectAd.objects.filter(state=DirectAd.WAITING).select_related("campaign__publisher").prefetch_related("campaign__placements")
            .exclude(campaign__state=Campaign.ENDED).order_by("sent_at", "id"))


OK, LOOK = "ok", "look"


def checks(ad: DirectAd) -> list[tuple[str, str, str]]:
    """What the portal can tell about a direct ad, for the person who
    decides: (ok or look, what was checked, what was found)."""
    publisher, out = ad.campaign.publisher, []
    out.append((LOOK, "The page it leads to", f"Open it and look: the store does not. It is {ad.domain}."))
    whose = own_domain(ad)
    if inside(ad):
        out.append((OK, "Whose website", "A page in one of our shops."))
    elif whose:
        out.append((OK, "Whose website", f"The one the advertiser gave: {publisher.website}"))
    else:
        out.append((LOOK, "Whose website", f"Not the one the advertiser gave: {publisher.website}" if whose is False else "The advertiser named no website."))
    found = price_in(ad.headline)
    out.append((LOOK, "The headline", f"Names a price or a rating: {found}") if found else (OK, "The headline", "No price and no rating found. The text and the picture are yours to read."))
    due = services.policy_due(publisher)
    out.append((LOOK, "The advertising policy", f"Version {due.version} is not accepted: it waits until it is.") if due else (OK, "The advertising policy", "Accepted, or none is in force."))
    try:
        check_picture_size(ad.picture.width, ad.picture.height)
        out.append((OK, "The picture", f"{ad.picture.width} x {ad.picture.height}, the right shape."))
    except Refused as refused:
        out.append((LOOK, "The picture", str(refused)))
    confirmed = DirectAd.objects.filter(campaign__publisher=publisher, decided_at__isnull=False).exclude(pk=ad.pk)
    good, refused = confirmed.filter(state=DirectAd.CONFIRMED).count(), confirmed.filter(state=DirectAd.REFUSED).count()
    if good or refused:
        out.append((LOOK if refused else OK, "Earlier ads", f"{good} confirmed, {refused} refused."))
    elif ad.decided_at:
        out.append((OK, "Earlier ads", "None, but you decided on this one before."))
    else:
        out.append((LOOK, "Earlier ads", "None: this is the advertiser's first."))
    return out


def missing_in(ad: DirectAd) -> list[str]:
    """The shops of a direct ad with no open place left."""
    open_ = {p.area for p in places()}
    return [AREA_NAMES[area] for area in ad.shops if area not in open_]
