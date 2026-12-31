"""Rating and reviewing an app: who may, what is written, the publisher's
answer, the votes, and the operator taking a review off the page.

**Every figure comes from here.** An app's average and count (App.rating_avg,
rating_count) are counted from its reviews whenever one of them changes, and
nothing else writes them: not a form, not the admin site, not a command. The
pages, the structured data and the catalog show those two.

Who may review: a signed-in account, once for each app. Not the app's own
publisher, and not the store's operators. An app nobody can have without
paying is reviewed by who paid for it; whoever paid is marked as a buyer.

Version: 0.1.0
"""

from __future__ import annotations

import logging
from decimal import ROUND_HALF_UP, Decimal

from django.conf import settings
from django.core.mail import send_mail
from django.db import transaction
from django.db.models import Avg, Case, Count, When
from django.urls import reverse
from django.utils import timezone

from ..billing.models import Order
from ..billing.services import bought_by
from ..store.models import App, PublisherMember
from ..store.services import Refused, audit
from .models import AppReview, Helpful

log = logging.getLogger(__name__)

FORMER_NAME = "Former user"
SORTS = [("helpful", "Most helpful"), ("new", "Newest"), ("critical", "Critical")]
CRITICAL = 3   # stars, and fewer


# -------------------------------------------------------------------- reading

def shown(app: App):
    return app.app_reviews.filter(removed_at__isnull=True)


def listed(app: App, sort: str = "", stars: int = 0):
    """An app's reviews as a page lists them."""
    rows = shown(app)
    if stars:
        rows = rows.filter(rating=stars)
    if sort == "critical":
        rows = rows.filter(rating__lte=CRITICAL)
    if sort == "new":
        return rows.order_by("-created", "-id")
    # Stars alone come after what has something to read.
    return rows.order_by("-helpful", Case(When(text="", then=1), default=0), "-created", "-id")


def distribution(app: App) -> list[dict]:
    """How many gave which stars, five first."""
    counts = dict(shown(app).order_by().values_list("rating").annotate(Count("id")))
    total = sum(counts.values()) or 1
    return [{"stars": stars, "count": counts.get(stars, 0), "percent": round(counts.get(stars, 0) * 100 / total)} for stars in (5, 4, 3, 2, 1)]


def of(app: App, user) -> AppReview | None:
    """What this account wrote about the app, taken off the page or not."""
    return app.app_reviews.filter(author=user).first() if user.is_authenticated else None


def public_name(user) -> str:
    """How somebody is asked to sign until they say otherwise: the first name
    and an initial. Never a part of the address, which is nobody's to read."""
    words = (user.name or "").split()
    if not words:
        return "UltraStore user"
    return (words[0] if len(words) == 1 else f"{words[0]} {words[-1][0].upper()}.")[:60]


def has_bought(app: App, user) -> bool:
    return bought_by(user).filter(app=app, status=Order.PAID).exists()


def refusal(app: App, user) -> str:
    """Why this account does not review the app; "" when it may."""
    if app.kind != "app":
        return "Only apps are reviewed."
    if user.is_staff:
        return "The store's own team does not review apps."
    if PublisherMember.objects.filter(publisher=app.publisher, user=user).exists():
        return f"You publish {app.name}. Its reviews are for the people who use it; you can answer them in the developer console."
    mine = of(app, user)
    if mine is not None and mine.removed_at:
        return f"The store took your review off the page: {mine.removed_reason}"
    if app.restricted_packages and not has_bought(app, user):
        return f"{app.name} is reviewed by the people who bought it. If you did so without signing in, your purchase can be added to this account in the UltraStore app."
    return ""


# -------------------------------------------------------------------- writing

def recount(app: App) -> None:
    """The app's two figures, from the reviews on its page. Written around
    App.save: a review is no change of the listing (App.updated)."""
    found = shown(app).aggregate(n=Count("id"), average=Avg("rating"))
    app.rating_count = found["n"]
    app.rating_avg = Decimal(str(found["average"] or 0)).quantize(Decimal("0.1"), ROUND_HALF_UP)
    App.objects.filter(pk=app.pk).update(rating_count=app.rating_count, rating_avg=app.rating_avg)


def _one_at_a_time(app: App) -> None:
    """Two reviews at once count each other."""
    App.objects.select_for_update().values_list("pk").get(pk=app.pk)


@transaction.atomic
def write(app: App, user, *, rating: int, title: str = "", text: str = "", name: str = "") -> tuple[AppReview, bool]:
    """The account's review of the app, and whether it is a new one."""
    _one_at_a_time(app)
    if why := refusal(app, user):
        raise Refused(why)
    release = app.latest_release()
    review = of(app, user)
    new = review is None
    if new:
        review = AppReview(app=app, author=user)
    else:
        review.edited_at = timezone.now()
    review.rating, review.title, review.text = rating, title.strip()[:120], text.strip()[:4000]
    review.name = name.strip()[:60] or public_name(user)
    review.version = release.version if release else ""
    review.bought = has_bought(app, user)
    review.save()
    recount(app)
    return review, new


@transaction.atomic
def take_back(review: AppReview) -> None:
    """Its writer deletes it. One the operator took off the page stays on
    record, so that deleting and writing again is no way around that."""
    if review.removed_at:
        raise Refused("The store took this review off the page already.")
    app = review.app
    _one_at_a_time(app)
    review.delete()
    recount(app)


def answer(review: AppReview, text: str) -> AppReview:
    """The publisher's reply, once or again; without a word it is gone."""
    review.reply = text.strip()[:2000]
    review.replied_at = timezone.now() if review.reply else None
    review.save(update_fields=["reply", "replied_at"])
    return review


@transaction.atomic
def vote(review: AppReview, user) -> bool:
    """Helpful, or no longer; whether it is now."""
    if review.author_id == user.pk:
        raise Refused("This is your own review.")
    if not (review.title or review.text):
        raise Refused("There is nothing to read in it.")
    AppReview.objects.select_for_update().values_list("pk").get(pk=review.pk)
    mark, now = Helpful.objects.get_or_create(review=review, user=user)
    if not now:
        mark.delete()
    review.helpful = review.votes.count()
    review.save(update_fields=["helpful"])
    return now


# ------------------------------------------------------------------- operator

@transaction.atomic
def remove(review: AppReview, actor, reason: str) -> AppReview:
    """Off the page and out of the average. Its writer is told why."""
    reason = reason.strip()[:300]
    if not reason:
        raise Refused("Say why: the writer of the review reads it.")
    if review.removed_at:
        return review
    _one_at_a_time(review.app)
    review.removed_at, review.removed_reason = timezone.now(), reason
    review.save(update_fields=["removed_at", "removed_reason"])
    recount(review.app)
    audit(actor, "review.remove", "review", review.target, reason=reason, rating=review.rating, title=review.title)
    transaction.on_commit(lambda: _tell(review, f"your review of {review.app.name} was taken off the page",
                                        f"The store took your review of {review.app.name} off the page.\n\nThe reason: {reason}\n\n"
                                        "If you think this is wrong, tell the store on the app's page:\n"
                                        f"{settings.BASE_URL}{reverse('store:report', args=[review.app.app_id])}\n"))
    return review


@transaction.atomic
def restore(review: AppReview, actor) -> AppReview:
    if not review.removed_at:
        return review
    _one_at_a_time(review.app)
    was = review.removed_reason
    review.removed_at, review.removed_reason = None, ""
    review.save(update_fields=["removed_at", "removed_reason"])
    recount(review.app)
    audit(actor, "review.restore", "review", review.target, was=was)
    transaction.on_commit(lambda: _tell(review, f"your review of {review.app.name} is back",
                                        f"Your review of {review.app.name} is on the page again:\n{settings.BASE_URL}{review.app.get_absolute_url()}#reviews\n"))
    return review


def _tell(review: AppReview, subject: str, text: str) -> None:
    if review.author.erased_at or not review.author.email:
        return
    try:
        send_mail(f"UltraStore: {subject}", text, None, [review.author.email])
    except Exception:   # noqa: BLE001 - the decision stands, whatever the mail server says
        log.exception("The writer of review %s was not told", review.target)


def named(target: str) -> AppReview | None:
    """The review a report names (AppReview.target)."""
    number = target.rpartition("/")[2]
    return AppReview.objects.select_related("app__publisher", "author").filter(pk=int(number)).first() if number.isdecimal() else None


def account_erased(user) -> None:
    """An erased account (accounts/closure.py): its reviews stay, with
    nobody's name on them."""
    AppReview.objects.filter(author=user).update(name=FORMER_NAME)
