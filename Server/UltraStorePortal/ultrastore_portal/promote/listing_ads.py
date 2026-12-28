"""A product's advertisement waits for the operator (since 0.27.0).

An app's releases are reviewed, so an app's own card needs no second look
when it is advertised. A product of the shops is its merchant's to change
whenever they like - its name, its line, its cover - so the operator looks
at its advertisement before it runs, as at a direct ad (direct.py), and
what was confirmed is what is shown: once the card reads or looks
different, the ad waits again. The price is not part of it - it changes
with every deal, and the card shows the one that holds.

The campaign's row is CampaignReview: made when the campaign is saved
(`sent`), decided here, sent again by the listing's own page when the card
changed (`listing_changed`). decide.py shows no product whose card is not
the one that was confirmed, whoever changed it and however.

Version: 0.1.0
"""

from __future__ import annotations

from django.conf import settings
from django.db import transaction
from django.utils import timezone

from ..store import constants as store_constants
from ..store.services import audit, notify
from . import services
from .models import Campaign, CampaignReview, card_of
from .services import Refused

CONFIRM, ASK, REFUSE = "confirm", "change", "refuse"
OK, LOOK = "ok", "look"


def needs_a_look(app) -> bool:
    return app is not None and app.kind in store_constants.PRODUCTS


def sent(campaign: Campaign) -> CampaignReview | None:
    """A campaign saved by its merchant: a new one waits, one the operator
    asked to change waits again, a confirmed one runs on - its budget and
    its places in its own shop change without another look."""
    if not needs_a_look(campaign.app):
        return None
    review, made = CampaignReview.objects.get_or_create(campaign=campaign)
    if not made and (review.state == CampaignReview.CHANGE or (review.state == CampaignReview.CONFIRMED and review.card != card_of(campaign.app))):
        _wait_again(review)
    campaign.review = review
    return review


def listing_changed(app) -> int:
    """The merchant saved the listing: its advertisements whose card is
    another one now wait again. How many."""
    if not needs_a_look(app):
        return 0
    card, again = card_of(app), 0
    for review in CampaignReview.objects.filter(campaign__app=app, state__in=(CampaignReview.CONFIRMED, CampaignReview.CHANGE)).exclude(
            campaign__state=Campaign.ENDED).exclude(card=card):
        _wait_again(review)
        again += 1
    return again


def _wait_again(review: CampaignReview) -> None:
    review.state, review.message, review.sent_at = CampaignReview.WAITING, "", timezone.now()
    review.save(update_fields=["state", "message", "sent_at"])


def waiting():
    """The queue, the longest waiting first."""
    return (CampaignReview.objects.filter(state=CampaignReview.WAITING, campaign__app__suspended=False).select_related("campaign__publisher", "campaign__app__product")
            .prefetch_related("campaign__placements").exclude(campaign__state=Campaign.ENDED).order_by("sent_at", "id"))


@transaction.atomic
def decide(review: CampaignReview, actor, action: str, message: str = "", version: str = "") -> CampaignReview:
    """The operator's decision; `version` is the card that was on their page."""
    # The row alone: a campaign need not have an app, and PostgreSQL locks nothing across such a join.
    review = CampaignReview.objects.select_for_update().get(pk=review.pk)
    message = message.strip()
    if review.state != CampaignReview.WAITING:
        raise Refused(f"This one is decided: {review.get_state_display().lower()}.")
    if version != review.version:
        raise Refused("The merchant changed the listing since you opened this page. Look at it again.")
    if action not in (CONFIRM, ASK, REFUSE):
        raise Refused("Confirm it, ask for a change, or refuse it.")
    if action != CONFIRM and not message:
        raise Refused("Say what to change, or why not: the merchant reads it.")
    campaign = review.campaign
    review.state = {CONFIRM: CampaignReview.CONFIRMED, ASK: CampaignReview.CHANGE, REFUSE: CampaignReview.REFUSED}[action]
    review.message, review.decided_by, review.decided_at = message, actor if getattr(actor, "pk", None) else None, timezone.now()
    review.card = card_of(campaign.app)   # what was looked at: another one waits again
    review.save()
    if action == REFUSE and campaign.state != Campaign.ENDED:
        campaign.state, campaign.ended_at = Campaign.ENDED, timezone.now()
        campaign.save(update_fields=["state", "ended_at", "updated"])
    audit(actor, f"promote.listing.{action}", "campaign", str(campaign.pk), app=campaign.app.app_id, message=message)
    subject, text = _mail(review, action)
    page = f"{settings.BASE_URL}/promote/campaigns/{campaign.pk}/"
    transaction.on_commit(lambda: notify(campaign.publisher, subject, "\n\n".join(filter(None, (text, message, page)))))
    return review


def _mail(review: CampaignReview, action: str) -> tuple[str, str]:
    name = review.campaign.app.name
    if action == CONFIRM:
        text = f"The advertisement for {name} is confirmed and appears by itself."
        if services.balance_of(review.campaign.publisher).amount <= 0:
            text += " Your advertising balance is empty: it appears as soon as there is one."
        return "your ad is confirmed", text
    if action == ASK:
        return "your ad needs a change", f"The advertisement for {name} is not shown yet. Change the listing and save it, and it is looked at again:"
    return "your ad was not accepted", f"The advertisement for {name} will not be shown, and nothing was charged for it:"


def checks(review: CampaignReview) -> list[tuple[str, str, str]]:
    """What the portal can tell about it, for the person who decides."""
    from .direct import price_in
    campaign, app, out = review.campaign, review.campaign.app, []
    product = app.product
    if product.live:
        out.append((OK, "The product", f"In the {product.shop_name.lower()}, released by the store.") if product.confirmed_at else
                   (LOOK, "The product", f"In the {product.shop_name.lower()}, and nobody here has looked at its page: it was published without a review."))
    else:
        out.append((LOOK, "The product", "It is not in the shop yet. The ad appears once it is."))
    found = price_in(f"{app.name} {app.summary}")
    out.append((LOOK, "The card's words", f"They name a price or a rating: {found}") if found else (OK, "The card's words", "No price and no rating found. The words and the cover are yours to read."))
    due = services.policy_due(campaign.publisher)
    out.append((LOOK, "The advertising policy", f"Version {due.version} is not accepted: it waits until it is.") if due else (OK, "The advertising policy", "Accepted, or none is in force."))
    decided = CampaignReview.objects.filter(campaign__publisher=campaign.publisher, decided_at__isnull=False).exclude(pk=review.pk)
    good, refused = decided.filter(state=CampaignReview.CONFIRMED).count(), decided.filter(state=CampaignReview.REFUSED).count()
    if good or refused:
        out.append((LOOK if refused else OK, "Earlier ads", f"{good} confirmed, {refused} refused."))
    elif review.decided_at:
        out.append((OK, "Earlier ads", "None, but you decided on this one before."))
    else:
        out.append((LOOK, "Earlier ads", "None: this is the merchant's first."))
    return out
