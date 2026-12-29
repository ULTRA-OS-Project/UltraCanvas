"""What the cloud storage earns and what it costs: the figures UltraCloud
Admin shows (Apps/UltraCloudAdmin; the addresses are api/storage_admin.py).

- **Income is money that moved.** Every payment of a storage order in the
  range, refunds and chargebacks taken off, with the tax in it told apart
  (billing/tax.py). A year paid at once is income of the day it was paid;
  what comes in month after month stands beside it (`now.monthly_net`).
- **What a hoster costs** is reckoned from what the bucket held on each day
  and from its prices on that day (HosterPrice): a gigabyte for a day is the
  month's price divided by the days of that month, less what the hoster
  gives free. It is an estimate of its bill, not the bill: a hoster may
  round every part of it up to a whole unit - Cloudflare does, to a
  gigabyte and to a million requests.
- **What the bucket held** is written down once a day (hosters.record). A
  day the timer left out has what the day before had. Before the first
  record nothing is known, and the figures say since when they know
  (`recorded_since`).

Money is reckoned in the store's currency for storage (services.setting
"currency"); payments in another one are listed beside it and not added.

Version: 0.1.0
"""

from __future__ import annotations

import calendar
import datetime as dt
from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass, field
from decimal import ROUND_HALF_UP, Decimal

from django.db.models import OuterRef, Subquery, Sum
from django.utils import timezone

from ..billing.models import Payment
from ..store import constants
from . import accounts, files, services
from .hosters import Prices, in_use
from .models import GIGABYTE, RENEWED, HosterPrice, StorageDay, StorageHoster, StoragePurchase, StoredContent, size_text
from .services import Refused

ZERO = Decimal(0)
MILLION = Decimal(1_000_000)
CHARGES = (Payment.SALE, Payment.RENEWAL)
MOST_DAYS = 3660
STEPS = ("day", "week", "month")
DAY = dt.timedelta(days=1)


# ------------------------------------------------------------------- the range

def _days_of(day: dt.date) -> int:
    return calendar.monthrange(day.year, day.month)[1]


def _month_before(day: dt.date, months: int, last: bool) -> dt.date:
    """The same day so many months earlier; the last of a month stays the last."""
    at = day.year * 12 + day.month - 1 - months
    year, month = at // 12, at % 12 + 1
    length = calendar.monthrange(year, month)[1]
    return dt.date(year, month, length if last else min(day.day, length))


def range_of(begin: dt.date, end: dt.date) -> tuple[dt.date, dt.date]:
    """The range asked for, up to today: of tomorrow nobody knows anything."""
    end = min(end, timezone.localdate())
    if begin > end:
        raise Refused("The range begins after it ends, or after today.")
    if (end - begin).days >= MOST_DAYS:
        raise Refused("The range has at most ten years.")
    return begin, end


def before(begin: dt.date, end: dt.date) -> tuple[dt.date, dt.date]:
    """What a range is held against: from the first of a month on the same
    days of as many months earlier - December up to the 20th beside November
    up to the 20th, a year beside the year before -, else the as many days
    right before it."""
    if begin.day == 1:
        months = (end.year - begin.year) * 12 + end.month - begin.month + 1
        return _month_before(begin, months, False), _month_before(end, months, end.day == _days_of(end))
    return begin - (end - begin) - DAY, begin - DAY


def step_of(begin: dt.date, end: dt.date) -> str:
    days = (end - begin).days + 1
    return "day" if days <= 45 else "week" if days <= 200 else "month"


def steps(begin: dt.date, end: dt.date, step: str) -> list[tuple[dt.date, dt.date]]:
    """The range cut into days, weeks from Monday on, or months; the first and the last may be short ones."""
    out, at = [], begin
    while at <= end:
        last = at if step == "day" else at + (6 - at.weekday()) * DAY if step == "week" else at.replace(day=_days_of(at))
        out.append((at, min(last, end)))
        at = last + DAY
    return out


# ------------------------------------------------------------------ the income

@dataclass
class Income:
    gross: Decimal = ZERO        # what came in, less what went back
    vat: Decimal = ZERO
    refunds: Decimal = ZERO      # what went back, the tax in it
    fees: Decimal = ZERO         # of the payment provider, by the operator's two numbers
    payments: int = 0
    reversals: int = 0

    @property
    def net(self) -> Decimal:
        return self.gross - self.vat

    def add(self, row: "_Moved", percent: Decimal, fixed: Decimal) -> None:
        if row.kind in CHARGES:
            self.gross, self.vat, self.payments = self.gross + row.amount, self.vat + row.vat, self.payments + 1
            self.fees += row.amount * percent / 100 + fixed
        else:   # the provider keeps its fee
            self.gross, self.vat, self.reversals = self.gross - row.amount, self.vat - row.vat, self.reversals + 1
            self.refunds += row.amount


@dataclass(frozen=True)
class _Moved:
    day: dt.date
    kind: str
    amount: Decimal
    vat: Decimal
    currency: str


def _moved(begin: dt.date, end: dt.date) -> list[_Moved]:
    rows = Payment.objects.filter(order__app__kind=constants.STORAGE, at__date__gte=begin, at__date__lte=end)
    return [_Moved(timezone.localdate(at), *rest) for at, *rest in rows.values_list("at", "kind", "amount", "vat_amount", "currency").iterator()]


def _provider_fee() -> tuple[Decimal, Decimal]:
    return Decimal(services.setting("payment_percent")), Decimal(services.setting("payment_fixed"))


# ---------------------------------------------------------------- what it costs

@dataclass
class Cost:
    """One hoster over a range."""

    storage: Decimal = ZERO
    requests: Decimal = ZERO
    traffic: Decimal = ZERO
    fixed: Decimal = ZERO
    writes: int = 0
    reads: int = 0
    bytes_out: int = 0
    held: int = 0            # the bytes of every day added up,
    days: int = 0            # and of how many days they are
    unpriced: int = 0        # days it kept files, or was asked for some, with no price entered

    @property
    def total(self) -> Decimal:
        return self.storage + self.requests + self.traffic + self.fixed

    @property
    def average(self) -> int:
        return self.held // self.days if self.days else 0


@dataclass
class Costs:
    hosters: dict[int, Cost] = field(default_factory=lambda: defaultdict(Cost))
    of_day: dict[dt.date, Decimal] = field(default_factory=lambda: defaultdict(Decimal))
    held: dict[dt.date, int] = field(default_factory=dict)     # all hosters' bytes, for the days that are known
    files: dict[dt.date, int] = field(default_factory=dict)

    @property
    def total(self) -> Decimal:
        return sum((cost.total for cost in self.hosters.values()), ZERO)

    @property
    def complete(self) -> bool:
        return not any(cost.unpriced for cost in self.hosters.values())


def _over(before_: int | Decimal, now: int | Decimal, free: int | Decimal) -> Decimal:
    """What of the step from `before_` to `now` is beyond what the month has free."""
    return Decimal(max(0, now - free)) - Decimal(max(0, before_ - free))


def _costs(begin: dt.date, end: dt.date, prices: Prices, today: tuple[int, dict] | None) -> Costs:
    """`today`: the hoster in use and what is kept there this moment, which no timer has written down yet."""
    out, first = Costs(), begin.replace(day=1)   # what is free of the requests is the month's: they are added up from its first day
    rows: dict[dt.date, list[StorageDay]] = defaultdict(list)
    for row in StorageDay.objects.filter(day__gte=first, day__lte=end):
        rows[row.day].append(row)
    last_day = StorageDay.objects.filter(day__lt=first, bytes__isnull=False).order_by("-day").values_list("day", flat=True).first()
    held = {row.hoster_id: (row.bytes, row.files) for row in StorageDay.objects.filter(day=last_day, bytes__isnull=False)} if last_day else {}
    month: dict[int, list[int]] = {}
    for number in range((end - first).days + 1):
        day = first + number * DAY
        if day.day == 1:
            month = defaultdict(lambda: [0, 0, 0])
        written = {row.hoster_id: (row.bytes, row.files) for row in rows[day] if row.bytes is not None}
        if today is not None and day == timezone.localdate():
            written = {**written, today[0]: (today[1]["bytes"], today[1]["files"])}
        held = written or held   # a day the timer left out has what the one before had; after a move the hoster before has nothing more
        asked, counts = {row.hoster_id: (row.writes, row.reads, row.bytes_out) for row in rows[day]}, day >= begin
        if counts and held:
            out.held[day], out.files[day] = sum(bytes_ for bytes_, _ in held.values()), sum(files_ for _, files_ in held.values())
        for hoster in {*held, *asked, *prices.rows}:
            price, share = prices.on(hoster, day), Decimal(1) / _days_of(day)
            cost, bytes_ = out.hosters[hoster] if counts else Cost(), held.get(hoster, (None, 0))[0]
            asked_before, now = month[hoster][:], [old + new for old, new in zip(month[hoster], asked.get(hoster, (0, 0, 0)))]
            month[hoster] = now
            if bytes_ is not None:
                cost.held, cost.days = cost.held + bytes_, cost.days + 1
            cost.writes, cost.reads, cost.bytes_out = (total + new - old for total, new, old in zip((cost.writes, cost.reads, cost.bytes_out), now, asked_before))
            if price is None:
                cost.unpriced += bool(bytes_) or now != asked_before
                continue
            if not counts:
                continue
            unit = Decimal(price.gigabyte)
            storage = max(ZERO, (bytes_ or 0) / unit - price.free_gigabytes) * price.per_gigabyte * share / price.rate
            requests = (_over(asked_before[0], now[0], price.free_writes) * price.per_million_writes
                        + _over(asked_before[1], now[1], price.free_reads) * price.per_million_reads) / MILLION / price.rate
            traffic = _over(asked_before[2] / unit, now[2] / unit, price.free_gigabytes_out) * price.per_gigabyte_out / price.rate
            fixed = price.monthly * share / price.rate
            cost.storage, cost.requests = cost.storage + storage, cost.requests + requests
            cost.traffic, cost.fixed = cost.traffic + traffic, cost.fixed + fixed
            out.of_day[day] += storage + requests + traffic + fixed
    return out


# ------------------------------------------------------------------- who pays

@dataclass(frozen=True)
class _Paid:
    """A storage order that was paid: whose, how much, from when to when."""

    buyer: int
    gigabytes: int
    title: str
    begin: dt.date
    end: dt.date
    monthly: Decimal       # what it brings a month from now on, 0 for one that is not renewed
    monthly_net: Decimal
    renews: bool


def _paid() -> list[_Paid]:
    last = Payment.objects.filter(order=OuterRef("order"), kind__in=CHARGES).order_by("-id").values("vat_percent")[:1]
    out = []
    for row in StoragePurchase.objects.filter(order__paid_at__isnull=False, order__valid_until__isnull=False, order__buyer__isnull=False).annotate(
            vat=Subquery(last)).values_list("order__buyer_id", "gigabytes", "title", "order__paid_at", "order__valid_until", "order__revoked_at", "order__list_price",
                                            "order__cycle", "order__subscription_status", "vat").iterator():
        buyer, gigabytes, title, paid_at, until, revoked, price, cycle, status, vat = row
        renews = status in RENEWED and revoked is None
        monthly = (price / (12 if cycle == "year" else 1)) if renews else ZERO
        end = until if revoked is None else min(until, timezone.localdate(revoked) - DAY)
        out.append(_Paid(buyer, gigabytes, title, timezone.localdate(paid_at), end, monthly, monthly / (1 + (vat or ZERO) / 100), renews))
    return out


def _spells(paid: list[_Paid]) -> list[tuple[dt.date, dt.date]]:
    """When an account paid without a gap: from, to. One for most accounts,
    however often it changed its package."""
    of: dict[int, list[tuple[dt.date, dt.date]]] = defaultdict(list)
    for row in paid:
        if row.end >= row.begin:
            of[row.buyer].append((row.begin, row.end))
    out = []
    for spans in of.values():
        spans.sort()
        begin, end = spans[0]
        for next_begin, next_end in spans[1:]:
            if next_begin <= end + DAY:
                end = max(end, next_end)
            else:
                out.append((begin, end))
                begin, end = next_begin, next_end
        out.append((begin, end))
    return out


class _Paying:
    def __init__(self, paid: list[_Paid]) -> None:
        spells = _spells(paid)
        self.begun, self.ended = sorted(begin for begin, _ in spells), sorted(end for _, end in spells)

    def on(self, day: dt.date) -> int:
        """How many accounts pay on this day."""
        return bisect_right(self.begun, day) - bisect_right(self.ended, day - DAY)

    def new(self, begin: dt.date, end: dt.date) -> int:
        return bisect_right(self.begun, end) - bisect_right(self.begun, begin - DAY)

    def left(self, begin: dt.date, end: dt.date) -> int:
        """Whose first day without it is in the range."""
        return bisect_right(self.ended, end - DAY) - bisect_right(self.ended, begin - 2 * DAY)


# ----------------------------------------------------------------- the figures

def cents(value: Decimal) -> str:
    return f"{value.quantize(Decimal('0.01'), ROUND_HALF_UP):f}"


def _fine(value: Decimal) -> str:
    """A day's cost is often less than a cent."""
    return f"{value.quantize(Decimal('0.0001'), ROUND_HALF_UP):f}"


def _month_cost(price: HosterPrice | None, bytes_: int, free: bool = True) -> Decimal:
    if price is None:
        return ZERO
    return max(ZERO, bytes_ / Decimal(price.gigabyte) - (price.free_gigabytes if free else 0)) * price.per_gigabyte / price.rate


def _packages(running: dict[int, _Paid], price: HosterPrice | None) -> list[dict]:
    """The packages as they are used today: who has them, what they keep,
    what they bring and what they cost a month. The accounts that keep files
    without paying are one of them. What the hoster gives free is taken off
    no package's cost: it belongs to none of them."""
    used = dict(StoredContent.objects.filter(state=StoredContent.KEPT, user__isnull=False).values_list("user").annotate(Sum("size")).order_by())
    of: dict[int, list] = defaultdict(lambda: [0, 0, ZERO, ZERO])
    titles = {}
    for buyer, row in running.items():
        line = of[row.gigabytes]
        line[0], line[1], line[2], line[3] = line[0] + 1, line[1] + int(used.pop(buyer, 0)), line[2] + row.monthly, line[3] + row.monthly_net
        titles.setdefault(row.gigabytes, row.title)
    out = [{"name": "", "size": size_text(services.free_gigabytes()), "gigabytes": float(services.free_gigabytes()), "paid": False,
            "accounts": len(used), "used_bytes": int(sum(used.values())), "monthly_gross": "0.00", "monthly_net": "0.00"}]
    for gigabytes in sorted(of):
        number, bytes_, gross, net = of[gigabytes]
        out.append({"name": titles[gigabytes], "size": size_text(gigabytes), "gigabytes": gigabytes, "paid": True, "accounts": number, "used_bytes": bytes_,
                    "monthly_gross": cents(gross), "monthly_net": cents(net)})
    for line in out:
        line["monthly_cost"] = cents(_month_cost(price, line["used_bytes"], free=False)) if price else None
    return out


def _summary(income: Income, costs: Costs, paying: _Paying, begin: dt.date, end: dt.date) -> dict:
    return {
        "from": begin.isoformat(), "to": end.isoformat(),
        "income": {"gross": cents(income.gross), "vat": cents(income.vat), "net": cents(income.net), "refunds": cents(income.refunds), "fees": cents(income.fees),
                   "payments": income.payments, "reversals": income.reversals},
        "cost": {"total": cents(costs.total), "complete": costs.complete},
        "result": cents(income.net - income.fees - costs.total),
        "accounts": {"paying": paying.on(end), "new": paying.new(begin, end), "left": paying.left(begin, end)},
        "used_bytes": costs.held.get(end),
    }


def figures(begin: dt.date, end: dt.date, step: str = "") -> dict:
    """Everything the dashboard shows, for the days from `begin` to `end`."""
    begin, end = range_of(begin, end)
    if step and step not in STEPS:
        raise Refused("A step is day, week or month.")
    step = step or step_of(begin, end)
    if step == "day" and (end - begin).days >= 400:
        raise Refused("By the day a range has at most 400 days.")
    currency, (percent, fixed), today = services.setting("currency"), _provider_fee(), timezone.localdate()
    hoster, totals, prices = in_use(), files.totals(), Prices()
    paid = _paid()
    paying, live = _Paying(paid), (hoster.pk, totals) if hoster else None

    def of(first: dt.date, last: dt.date) -> tuple[list[_Moved], dict[str, Decimal], Income, Costs]:
        rows, other, income = _moved(first, last), defaultdict(Decimal), Income()
        for row in rows:
            if row.currency == currency:
                income.add(row, percent, fixed)
            else:
                other[row.currency] += row.amount if row.kind in CHARGES else -row.amount
        return [row for row in rows if row.currency == currency], other, income, _costs(first, last, prices, live)

    moved, other, income, costs = of(begin, end)
    past = before(begin, end)
    _, _, income_before, costs_before = of(*past)

    # The course of the range.
    cut = steps(begin, end, step)
    ends = [last for _, last in cut]
    earned = [Income() for _ in cut]
    for row in moved:
        earned[_place(ends, row.day)].add(row, percent, fixed)
    course = [{"from": first.isoformat(), "to": last.isoformat(), "net": cents(money.net), "fees": cents(money.fees),
               "cost": _fine(sum((costs.of_day[first + n * DAY] for n in range((last - first).days + 1)), ZERO)), "used_bytes": costs.held.get(last),
               "paying": paying.on(last), "new": paying.new(first, last)}
              for (first, last), money in zip(cut, earned)]

    # What there is now, whatever the range.
    running: dict[int, _Paid] = {}
    for row in paid:
        if row.begin <= today <= row.end and (row.buyer not in running or (row.gigabytes, row.renews) > (running[row.buyer].gigabytes, running[row.buyer].renews)):
            running[row.buyer] = row
    price = prices.on(hoster.pk, today) if hoster else None
    fixed_now = sum((p.monthly / p.rate for h in prices.rows if (p := prices.on(h, today))), ZERO)
    now = {
        "accounts": totals["accounts"], "paying": len(running), "ending": sum(not row.renews for row in running.values()),
        "nearly_full": accounts.overview("nearly").count(), "over": accounts.overview("over").count(), "stopped": accounts.overview("stopped").count(),
        "files": totals["files"], "used_bytes": totals["bytes"], "sold_bytes": sum(row.gigabytes for row in running.values()) * GIGABYTE,
        "monthly_gross": cents(sum((row.monthly for row in running.values()), ZERO)), "monthly_net": cents(sum((row.monthly_net for row in running.values()), ZERO)),
        "monthly_cost": cents(_month_cost(price, totals["bytes"]) + fixed_now) if price or not totals["bytes"] else None,
    }
    names = {row.pk: row for row in StorageHoster.objects.all()}
    since = StorageDay.objects.filter(bytes__isnull=False).order_by("day").values_list("day", flat=True).first()
    return {
        **_summary(income, costs, paying, begin, end), "step": step, "currency": currency, "connected": hoster is not None,
        "recorded_since": since.isoformat() if since else today.isoformat() if hoster else None,
        "fees_known": bool(percent or fixed), "other_currencies": {name: cents(amount) for name, amount in sorted(other.items())},
        "now": now, "before": _summary(income_before, costs_before, paying, *past), "packages": _packages(running, price), "course": course,
        "hosters": [{"id": pk, "name": names[pk].name, "in_use": hoster is not None and pk == hoster.pk, "priced": not cost.unpriced,
                     "average_bytes": cost.average, "writes": cost.writes, "reads": cost.reads, "bytes_out": cost.bytes_out,
                     **{part: cents(getattr(cost, part)) for part in ("storage", "requests", "traffic", "fixed", "total")}}
                    for pk, cost in sorted(costs.hosters.items(), key=lambda at: (-at[1].total, names[at[0]].name))
                    if cost.days or cost.total or cost.writes or cost.reads or (hoster is not None and pk == hoster.pk)],
    }


def _place(ends: list[dt.date], day: dt.date) -> int:
    """Which step a day is in, by the steps' last days."""
    return bisect_right(ends, day - DAY)
