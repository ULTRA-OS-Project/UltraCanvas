"""Who keeps the files for the store, at which prices, and how much it was
day by day: what economics.py reckons the costs from.

- **A hoster's prices are data** and have the day they begin: a day of the
  past keeps the price it had.
- **What the bucket holds** is written down once a day by the timer
  (`record`, called from files.maintain).
- **The requests** are counted as they are made possible (`count`): a file
  that arrived is one that stores and one that looks, a link to fetch one
  that fetches. A link that is followed twice counts once.

Changes are the operator's with `money.manage`, and stand in the audit log
(api/storage_admin.py).

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import re
from bisect import bisect_right
from collections import defaultdict
from decimal import Decimal
from urllib.parse import urlsplit

from django.conf import settings
from django.db import transaction
from django.db.models import F
from django.utils import timezone

from ..billing import services as billing
from ..store.services import audit
from . import objects, services
from .models import HosterPrice, StorageDay, StorageHoster
from .services import Refused


# ------------------------------------------------------ the hosters and prices

def in_use() -> StorageHoster | None:
    """Whose bucket the portal stores the files in now; None without one. A
    hoster nobody entered yet is entered under its endpoint's name, so that
    what it keeps is written down from the first day - its prices can be
    entered later."""
    if not objects.connected():
        return None
    host = (urlsplit(settings.STORAGE_ENDPOINT).hostname or "").lower()
    known = [h for h in StorageHoster.objects.exclude(address="") if host == h.address or host.endswith("." + h.address)]
    if known:
        return max(known, key=lambda h: len(h.address))
    return StorageHoster.objects.get_or_create(name=host[:80], defaults={"address": host[:120]})[0]


def save_hoster(name: str, address: str, actor, hoster: StorageHoster | None = None) -> StorageHoster:
    name, address = " ".join(name.split()), address.strip().lower().strip(".")
    if not name or len(name) > 80:
        raise Refused("A hoster needs a name of at most 80 letters.")
    if address and (len(address) > 120 or not re.fullmatch(r"[a-z0-9-]+(\.[a-z0-9-]+)*", address)):
        raise Refused("The address is what the hoster's endpoints end with, such as r2.cloudflarestorage.com, with no https:// and no path.")
    others = StorageHoster.objects.exclude(pk=hoster.pk if hoster else None)
    if others.filter(name__iexact=name).exists():
        raise Refused(f"There is a hoster named {name} already.")
    if address and others.filter(address=address).exists():
        raise Refused("Another hoster has this address already.")
    made = hoster is None
    hoster = hoster or StorageHoster()
    hoster.name, hoster.address = name, address
    hoster.save()
    audit(actor, "storage.hoster", "storage_hoster", str(hoster.pk), new=made, name=name, address=address)
    return hoster


def delete_hoster(hoster: StorageHoster, actor) -> None:
    if hoster.days.exists():
        raise Refused("Files were kept there: without this hoster the figures of those days would be wrong. Enter a price of 0 from the day it costs nothing any more.")
    audit(actor, "storage.hoster_deleted", "storage_hoster", str(hoster.pk), name=hoster.name)
    hoster.delete()


# What a price has beside its day, its currency and its gigabyte: the digits after the point, and what it is called.
AMOUNTS = {
    "rate": (6, "The exchange rate"), "per_gigabyte": (6, "The price of a gigabyte"), "free_gigabytes": (2, "The free gigabytes"),
    "per_million_writes": (6, "The price of a million writing requests"), "free_writes": (0, "The free writing requests"),
    "per_million_reads": (6, "The price of a million reading requests"), "free_reads": (0, "The free reading requests"),
    "per_gigabyte_out": (6, "The price of a gigabyte fetched"), "free_gigabytes_out": (2, "The free gigabytes fetched"),
    "monthly": (2, "The fixed amount a month"),
}


def save_price(hoster: StorageHoster, day: dt.date, currency: str, gigabyte: int, amounts: dict[str, str], actor) -> HosterPrice:
    """What the hoster takes from this day on, entered or corrected. An
    amount that is not named is 0, the rate 1."""
    currency = currency.strip().upper()
    if not re.fullmatch("[A-Z]{3}", currency):
        raise Refused("A currency is its three letters, such as USD.")
    if gigabyte not in (HosterPrice.THOUSAND, HosterPrice.BINARY):
        raise Refused("A gigabyte has 1000000000 or 1073741824 bytes.")
    values = {}
    for name, (places, what) in AMOUNTS.items():
        text = str(amounts.get(name) or ("1" if name == "rate" else "0")).replace(",", ".")
        value = billing.parse_money(text)
        if value is None or not 0 <= value < 10 ** 8 or value != value.quantize(Decimal(1).scaleb(-places)):
            raise Refused(f"{what} is a number from 0 up" + (f", with at most {places} digits after the point." if places else ", a whole one."))
        values[name] = value
    if not values["rate"]:
        raise Refused("The exchange rate is more than 0.")
    if currency == services.setting("currency") and values["rate"] != 1:
        raise Refused(f"The store reckons in {currency} itself: the exchange rate is 1.")
    values["free_writes"], values["free_reads"] = int(values["free_writes"]), int(values["free_reads"])
    price, made = HosterPrice.objects.update_or_create(hoster=hoster, valid_from=day, defaults={"currency": currency, "gigabyte": gigabyte, **values})
    audit(actor, "storage.hoster_price", "storage_hoster", str(hoster.pk), name=hoster.name, new=made, valid_from=day.isoformat(), currency=currency,
          **{name: f"{Decimal(value):f}" for name, value in values.items()})
    return price


def delete_price(price: HosterPrice, actor) -> None:
    audit(actor, "storage.hoster_price_deleted", "storage_hoster", str(price.hoster_id), name=price.hoster.name, valid_from=price.valid_from.isoformat())
    price.delete()


class Prices:
    """Every hoster's prices, to ask for the one of a day."""

    def __init__(self) -> None:
        self.rows: dict[int, list[HosterPrice]] = defaultdict(list)
        for price in HosterPrice.objects.order_by("valid_from"):
            self.rows[price.hoster_id].append(price)
        self.days = {hoster: [price.valid_from for price in rows] for hoster, rows in self.rows.items()}

    def on(self, hoster: int, day: dt.date) -> HosterPrice | None:
        at = bisect_right(self.days.get(hoster, []), day)
        return self.rows[hoster][at - 1] if at else None


# ----------------------------------------------------------- what is written down

def count(*, writes: int = 0, reads: int = 0, bytes_out: int = 0) -> None:
    """Requests made possible today, counted once what they belong to is
    committed: nobody's upload waits for the day's row, and one that cannot
    be counted is served all the same."""
    transaction.on_commit(lambda: _count(writes, reads, bytes_out), robust=True)


def _count(writes: int, reads: int, bytes_out: int) -> None:
    hoster = in_use()
    if hoster is None:
        return
    day, _ = StorageDay.objects.get_or_create(hoster=hoster, day=timezone.localdate())
    StorageDay.objects.filter(pk=day.pk).update(writes=F("writes") + writes, reads=F("reads") + reads, bytes_out=F("bytes_out") + bytes_out)


def record(held: dict) -> StorageDay | None:
    """What the bucket holds (files.totals), as today's row; a second time today it is the later one."""
    hoster = in_use()
    if hoster is None:
        return None
    return StorageDay.objects.update_or_create(hoster=hoster, day=timezone.localdate(), defaults=held)[0]
