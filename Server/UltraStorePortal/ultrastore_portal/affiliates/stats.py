"""The affiliate's numbers, and the risk score the daily maintenance
writes.

**The dashboard** (`dashboard`): for a period - 7, 30, 90 or 365 days - the
clicks, the sales, the new customers and what was earned; the earnings by
week over the last twelve, by source (links, customers, the share of
affiliates brought in); the campaigns (`?s=` labels) with their clicks,
sales and earnings; the products that sold. Clicks older than the days a
link counts live on as counts per day (ClickDay), so a year's figures are
whole.

**The risk score** (`risk`): what the design's phase 4 calls fraud scoring
on the click aggregates, as far as the portal's own data reaches. Points
for patterns that are not proof of anything - a flood of clicks that sells
nothing, a burst on one day, sales that are mostly given back, customers
signed up at one address domain in a day, several sales to the same payer -
with the finding behind each, written to the profile for the operator's
eye. Three points mark the affiliate on the operator's list. Nothing is
blocked by a score: the operator looks, and decides on the record.

Version: 0.13.0
"""

from __future__ import annotations

import datetime as dt
import statistics
from collections import Counter, defaultdict
from decimal import Decimal

from django.conf import settings
from django.db.models import Count, Sum
from django.utils import timezone

from .models import AffiliateProfile, Binding, Click, ClickDay, Commission

ZERO = Decimal("0.00")
PERIODS = (7, 30, 90, 365)
WEEKS = 12


def _clicks_since(profile: AffiliateProfile, since: dt.date, until: dt.date | None = None) -> dict[tuple[str, str], int]:
    """Clicks per (label, app id) from `since`, the live rows and the
    counted days together."""
    out: Counter = Counter()
    live = Click.objects.filter(affiliate=profile, at__date__gte=since)
    days = ClickDay.objects.filter(affiliate=profile, day__gte=since)
    if until is not None:
        live, days = live.filter(at__date__lte=until), days.filter(day__lte=until)
    for row in live.values("label", "app__app_id").annotate(n=Count("id")):
        out[(row["label"], row["app__app_id"] or "")] += row["n"]
    for row in days.values("label", "app__app_id").annotate(n=Sum("clicks")):
        out[(row["label"], row["app__app_id"] or "")] += int(row["n"] or 0)
    return dict(out)


def _by_day(profile: AffiliateProfile, since: dt.date) -> dict[dt.date, int]:
    out: Counter = Counter()
    for click in Click.objects.filter(affiliate=profile, at__date__gte=since).values_list("at", flat=True):
        out[timezone.localtime(click).date()] += 1
    for day, n in ClickDay.objects.filter(affiliate=profile, day__gte=since).values_list("day", "clicks"):
        out[day] += n
    return dict(out)


def dashboard(profile: AffiliateProfile, days: int = 30, today: dt.date | None = None) -> dict:
    today = today or timezone.localdate()
    days = days if days in PERIODS else 30
    since = today - dt.timedelta(days=days - 1)
    clicks = _clicks_since(profile, since)
    lines = list(Commission.objects.filter(affiliate=profile, created__date__gte=since).select_related("order"))
    sales = [l for l in lines if l.state != Commission.REVERSAL and l.basis != Commission.SUPER]
    earned: dict[str, Decimal] = defaultdict(lambda: ZERO)
    for line in lines:
        if line.state != Commission.FORFEITED:
            earned[line.currency] += line.amount
    # By campaign: the clicks, the sales and the money a label brought.
    campaigns: dict[str, dict] = {}
    def campaign(label: str) -> dict:
        return campaigns.setdefault(label, {"label": label, "clicks": 0, "sales": 0, "earned": defaultdict(lambda: ZERO)})
    for (label, _), n in clicks.items():
        campaign(label)["clicks"] += n
    for line in sales:
        campaign(line.label)["sales"] += 1
    for line in lines:
        if line.basis != Commission.SUPER and line.state != Commission.FORFEITED:
            campaign(line.label)["earned"][line.currency] += line.amount
    # By product.
    products: dict[str, dict] = {}
    for line in sales:
        row = products.setdefault(line.order.app_name, {"product": line.order.app_name, "sales": 0, "earned": defaultdict(lambda: ZERO)})
        row["sales"] += 1
    for line in lines:
        if line.basis != Commission.SUPER and line.state != Commission.FORFEITED and line.order.app_name in products:
            products[line.order.app_name]["earned"][line.currency] += line.amount
    def money(sums: dict) -> list[dict]:
        return [{"currency": c, "amount": sums[c]} for c in sorted(sums)]
    for row in campaigns.values():
        row["earned"] = money(row["earned"])
        row["rate"] = f"{row['sales'] * 100 / row['clicks']:.1f}" if row["clicks"] else "-"
    for row in products.values():
        row["earned"] = money(row["earned"])
    # By week, the last twelve: links, customers, the share - per currency.
    first_week = today - dt.timedelta(days=today.weekday() + 7 * (WEEKS - 1))
    weeks = [{"from": first_week + dt.timedelta(days=7 * i), "links": defaultdict(lambda: ZERO), "customers": defaultdict(lambda: ZERO),
              "share": defaultdict(lambda: ZERO), "total": defaultdict(lambda: ZERO)} for i in range(WEEKS)]
    for line in Commission.objects.filter(affiliate=profile, created__date__gte=first_week).exclude(state=Commission.FORFEITED):
        index = (timezone.localtime(line.created).date() - first_week).days // 7
        if 0 <= index < WEEKS:
            key = {Commission.PRODUCT_LINK: "links", Commission.BOUND_CUSTOMER: "customers", Commission.SUPER: "share"}[line.basis]
            weeks[index][key][line.currency] += line.amount
            weeks[index]["total"][line.currency] += line.amount
    currencies = sorted({c for week in weeks for c in week["total"]} | set(earned))
    chart = []
    for currency in currencies:
        top = max((week["total"][currency] for week in weeks), default=ZERO)
        bars = []
        for week in weeks:
            total = week["total"][currency]
            bars.append({"from": week["from"], "links": week["links"][currency], "customers": week["customers"][currency], "share": week["share"][currency],
                         "total": total, "height": int(total * 100 / top) if top > 0 and total > 0 else 0})
        chart.append({"currency": currency, "weeks": bars, "top": top})
    return {"days": days, "since": since, "periods": PERIODS, "clicks": sum(clicks.values()), "sales": len(sales),
            "customers": Binding.objects.filter(affiliate=profile, created__date__gte=since).count(), "earned": money(earned),
            "campaigns": sorted(campaigns.values(), key=lambda r: (-r["clicks"], r["label"])),
            "products": sorted(products.values(), key=lambda r: (-r["sales"], r["product"])), "chart": chart}


# ------------------------------------------------------------------- risk

FLOOD_CLICKS = 500     # clicks in a week that sold nothing in a month
BURST_FACTOR = 5       # a day's clicks against the month's median
BURST_LEAST = 50
BACK_SHARE = Decimal("30")   # percent of the sales' money given back, with at least three sales
SAME_DOMAIN = 3        # customers signed up at one address domain in one day
SAME_PAYER = 3         # sales to one payer's address


def risk(profile: AffiliateProfile, today: dt.date | None = None) -> tuple[int, list[str]]:
    """The score and its findings, from the last 90 days."""
    today = today or timezone.localdate()
    score, notes = 0, []
    month, quarter = today - dt.timedelta(days=29), today - dt.timedelta(days=89)
    by_day = _by_day(profile, quarter)
    week = sum(n for day, n in by_day.items() if day >= today - dt.timedelta(days=6))
    sales_month = Commission.objects.filter(affiliate=profile, created__date__gte=month).exclude(state=Commission.REVERSAL).exclude(basis=Commission.SUPER).count()
    if week >= FLOOD_CLICKS and sales_month == 0:
        score += 2
        notes.append(f"{week} clicks in seven days and no sale in thirty.")
    month_days = [n for day, n in by_day.items() if day >= month]
    if month_days:
        median = statistics.median(month_days)
        burst = max(month_days)
        if burst >= BURST_LEAST and burst >= BURST_FACTOR * max(median, 1):
            day = next(d for d, n in by_day.items() if n == burst and d >= month)
            score += 1
            notes.append(f"A burst of {burst} clicks on {day.isoformat()} against a median of {int(median)} a day.")
    lines = list(Commission.objects.filter(affiliate=profile, created__date__gte=quarter).exclude(basis=Commission.SUPER).select_related("order"))
    earned = sum((l.amount for l in lines if l.state != Commission.REVERSAL), ZERO)
    back = -sum((l.amount for l in lines if l.state == Commission.REVERSAL), ZERO)
    sales = [l for l in lines if l.state != Commission.REVERSAL]
    if len(sales) >= 3 and earned > 0 and back * 100 / earned >= BACK_SHARE:
        score += 2
        notes.append(f"{back} of {earned} earned in ninety days was given back ({int(back * 100 / earned)} %).")
    payers = Counter(l.order.payer_email.strip().lower() for l in sales if l.order.payer_email)
    for payer, n in payers.most_common(1):
        if n >= SAME_PAYER:
            score += 1
            notes.append(f"{n} sales to the same payer's address.")
    domains: Counter = Counter()
    for created, email in Binding.objects.filter(affiliate=profile, created__date__gte=quarter).values_list("created", "customer__email"):
        if "@" in (email or ""):
            domains[(timezone.localtime(created).date(), email.rsplit("@", 1)[1].lower())] += 1
    for (day, domain), n in domains.most_common(1):
        if n >= SAME_DOMAIN and domain not in ("gmail.com", "googlemail.com", "outlook.com", "hotmail.com", "yahoo.com", "icloud.com", "gmx.de", "web.de"):
            score += 2
            notes.append(f"{n} customers signed up at @{domain} on {day.isoformat()}.")
    return score, notes


def score_all(today: dt.date | None = None) -> int:
    """Every active or paused affiliate's score, written to the profile."""
    now = timezone.now()
    count = 0
    for profile in AffiliateProfile.objects.filter(state__in=[AffiliateProfile.ACTIVE, AffiliateProfile.PAUSED, AffiliateProfile.BLOCKED]):
        score, notes = risk(profile, today)
        AffiliateProfile.objects.filter(pk=profile.pk).update(risk_score=min(score, 99), risk_notes="\n".join(notes), risk_checked=now)
        count += 1
    return count
