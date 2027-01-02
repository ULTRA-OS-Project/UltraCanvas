"""What waits for the operator, in one place: the questions people asked
(Help), the ads to confirm, the apps' releases, the shops' new products,
the publishers and affiliates that applied, the open reports - and what is
switched on without what belongs to it. The operator's pages show the
numbers, and the team's applications ask for it (GET /v1/operators/waiting,
api/operators.py) to warn whoever is not looking at a page. An operator is told of the areas their roles open
(accounts/roles.py), and of nothing else.

Nothing here decides anything: each entry names the page it is decided on,
and what it is (`target`), for an application that opens it itself.
"""

from __future__ import annotations

import datetime as dt
from dataclasses import dataclass, field, replace

from django.conf import settings
from django.urls import reverse

from .accounts import factor_removal
from .accounts.operators import opens
from .affiliates.models import AffiliateProfile
from .billing import refunds
from .feedback import conversations, mailboxes
from .promote import direct, listing_ads
from .promote.models import PolicyVersion
from .shops import services as shops
from .store.models import Publisher, Release, Report
from .store.services import report_names
from .verify import services as verify

ITEMS = 20   # of each kind; the count says how many there are


@dataclass
class Entry:
    id: str           # the same one for as long as it waits: a client knows by it what is new
    title: str
    by: str
    since: dt.datetime
    url: str
    target: tuple[str, str] = ("", "")   # what it is and which: ("report", "12")
    asked_by: int | None = None          # the operator who asked for it: somebody else decides


@dataclass
class Group:
    kind: str
    name: str
    area: str         # who reads it (accounts/roles.py)
    permission: str   # who decides on it
    count: int = 0
    url: str = ""
    entries: list[Entry] = field(default_factory=list)

    @property
    def oldest(self) -> dt.datetime | None:
        return self.entries[0].since if self.entries else None


def _ads() -> list[Entry]:
    """Both kinds, the longest waiting first."""
    rows = [Entry(f"ad-{ad.campaign_id}-{ad.sent_at:%Y%m%d%H%M%S}", ad.headline, ad.campaign.publisher.name, ad.sent_at, reverse("operator:ad", args=[ad.campaign_id]), ("ad", str(ad.campaign_id)))
            for found in (direct.waiting(), listing_ads.waiting()) for ad in found]
    return sorted(rows, key=lambda row: row.since)


def ads_count() -> int:
    return direct.waiting().count() + listing_ads.waiting().count() if settings.PROMOTE else 0


def questions_count() -> int:
    return conversations.waiting().count()


def products_count() -> int:
    return shops.waiting().count()


def _operator(user) -> str:
    return user.display_name if user is not None else "somebody"


def _check(case) -> tuple[str, str]:
    """What a case is called outside its own page: an organisation's name, and
    never a person's - a trader's name is one."""
    what = ", ".join(verify.todo(case).operator.values())
    if case.about_a_person:
        return "A person's identity", what
    return case.organisation.kind_of.name if case.organisation.kind_of.is_person else case.organisation.name, what


def groups() -> list[Group]:
    """Every kind, empty ones too, in the order a person would take them."""
    out = []
    questions = conversations.waiting()
    out.append(Group("help", "Questions to answer", "feedback", "feedback.answer", questions.count(), reverse("operator:home"), [
        Entry(f"help-{h.item_id}-{h.waiting_since:%Y%m%d%H%M%S}", h.item.title, h.item.author_name, h.waiting_since, reverse("operator:home"), ("conversation", str(h.item_id)))
        for h in questions[:ITEMS]]))
    factors = factor_removal.to_confirm()
    out.append(Group("factors", "Lost second factors to confirm", "people", "people.help", factors.count(), reverse("operator:home"), [
        Entry(f"factor-{r.pk}", "A lost second factor" + (", asked for again" if r.again else ""), f"asked by {_operator(r.started_by)}", r.started_at, reverse("operator:home"),
              ("factor", str(r.pk)), r.started_by_id) for r in factors[:ITEMS]]))
    wanted = refunds.waiting()
    out.append(Group("refunds", "Refunds to decide", "orders", "money.manage", wanted.count(), reverse("operator:orders"), [
        Entry(f"refund-{r.pk}", f"{r.amount} {r.currency}: {r.order.app_name}", f"asked by {_operator(r.asked_by)}", r.asked_at, reverse("operator:order", args=[r.order_id]),
              ("refund", r.order.public_id), r.asked_by_id) for r in wanted[:ITEMS]]))
    if settings.PROMOTE:
        ads = _ads()
        out.append(Group("ads", "Ads to confirm", "programmes", "programmes.manage", len(ads), reverse("operator:ads"), ads[:ITEMS]))
    releases = Release.objects.filter(state=Release.SUBMITTED).select_related("app__publisher").order_by("submitted_at", "id")
    out.append(Group("apps", "App releases to review", "store", "review.decide", releases.count(), reverse("operator:home"), [
        Entry(f"release-{r.pk}-{r.submitted_at:%Y%m%d%H%M%S}", f"{r.app.name} {r.version}", r.app.publisher.name, r.submitted_at, reverse("operator:release", args=[r.pk]), ("release", str(r.pk)))
        for r in releases[:ITEMS]]))
    products = shops.waiting()
    out.append(Group("products", "Products to release", "store", "review.decide", products.count(), reverse("operator:home") + "#products", [
        Entry(f"product-{p.pk}-{p.submitted_at:%Y%m%d%H%M%S}", p.app.name, f"{p.app.publisher.name}, {p.shop_name}", p.submitted_at, reverse("operator:product", args=[p.app.app_id]), ("product", p.app.app_id))
        for p in products[:ITEMS]]))
    applied = Publisher.objects.filter(state=Publisher.APPLIED).order_by("created", "id")
    out.append(Group("publishers", "Publishers that applied", "store", "review.decide", applied.count(), reverse("operator:home"), [
        Entry(f"publisher-{p.pk}", p.name, p.support_email, p.created, reverse("operator:publisher", args=[p.slug]), ("publisher", p.slug)) for p in applied[:ITEMS]]))
    if settings.AFFILIATES:
        affiliates = AffiliateProfile.objects.filter(state=AffiliateProfile.APPLIED).order_by("created", "id")
        out.append(Group("affiliates", "Affiliates that applied", "programmes", "programmes.manage", affiliates.count(), reverse("operator:affiliates"), [
            Entry(f"affiliate-{a.pk}", a.handle, a.legal_name, a.created, reverse("operator:affiliate", args=[a.pk]), ("affiliate", str(a.pk))) for a in affiliates[:ITEMS]]))
    if settings.VERIFY:
        out.append(Group("verify", "Checks to decide", "verify", "verify.decide", verify.waiting_count(), reverse("operator:verify"), [
            Entry(f"verify-{c.public_id}-{c.since:%Y%m%d%H%M%S}", *_check(c), c.since, reverse("operator:verify_case", args=[c.public_id]), ("verify", c.public_id)) for c in verify.waiting()[:ITEMS]]))
    reports = Report.objects.filter(state=Report.OPEN).order_by("created", "id")
    open_reports = list(reports[:ITEMS])
    names = report_names(open_reports)
    out.append(Group("reports", "Open reports", "reports", "reports.handle", reports.count(), reverse("operator:home"), [
        Entry(f"report-{r.pk}", f"{r.kind}: {names[r.pk]}", r.text[:120], r.created, reverse("operator:report", args=[r.pk]), ("report", str(r.pk))) for r in open_reports]))
    return out


def _without(group: Group, user) -> Group:
    """The group without what this operator asked for: it waits for somebody else."""
    others = [entry for entry in group.entries if entry.asked_by is None or entry.asked_by != user.pk]
    return replace(group, count=group.count - (len(group.entries) - len(others)), entries=others)


def notices(user) -> list[dict]:
    """What is switched on without what belongs to it, in the areas this
    operator reads."""
    out = []
    if opens(user, "programmes") and settings.PROMOTE and PolicyVersion.current() is None:
        out.append({"kind": "policy", "text": "Advertising is on and no advertising policy is in force: advertisers accept nothing when they send an ad.",
                    "url": reverse("operator:policy")})
    if opens(user, "feedback"):
        out += [{"kind": "mailbox", "text": f"The mailbox {box['address']} could not be read for more than an hour: {box['trouble']}.", "url": reverse("operator:home")} for box in mailboxes.silent()]
    if opens(user, "verify"):
        out += [{"kind": "verify", "text": text, "url": reverse("operator:verify")} for text in verify.missing()]
    return out


def describe(user) -> dict:
    """The same as the team's application reads it."""
    found = [_without(group, user) for group in groups() if opens(user, group.area)]
    return {
        "count": sum(group.count for group in found),
        "url": settings.BASE_URL + reverse("operator:home"),
        "groups": [{
            "kind": group.kind, "name": group.name, "area": group.area, "count": group.count, "oldest": group.oldest.isoformat() if group.oldest else None,
            "yours": user.may(group.permission), "url": settings.BASE_URL + group.url,
            "items": [{"id": e.id, "title": e.title, "by": e.by, "since": e.since.isoformat(), "url": settings.BASE_URL + e.url,
                       "target": {"kind": e.target[0], "id": e.target[1]}} for e in group.entries],
        } for group in found],
        "notices": [{**notice, "url": settings.BASE_URL + notice["url"]} for notice in notices(user)],
    }
