"""Cloudflare R2, the first hoster, with the prices of its Standard storage
as its pages had them on 2026-12-29 (developers.cloudflare.com/r2/pricing/),
in US dollars without tax. What it keeps for a month rises from $0.015 to
$0.0185 a gigabyte: on 2027-01-01 for who subscribes from that day on, on
2027-03-15 for who did before. The earlier day stands here, the careful one;
who has the later one moves it in UltraCloud Admin.

Its pages do not say whether a gigabyte of the bill is 1000^3 or 1024^3
bytes: the smaller one stands here, which reckons 7 % more. The euro is at
the European Central Bank's rate of 2026-12-18."""

import datetime as dt
from decimal import Decimal

from django.db import migrations

RATE = Decimal("1.0704")
PRICES = [(dt.date(2026, 1, 1), Decimal("0.015")), (dt.date(2027, 1, 1), Decimal("0.0185"))]


def seed(apps, schema_editor):
    hoster, made = apps.get_model("storage", "StorageHoster").objects.get_or_create(name="Cloudflare R2", defaults={"address": "r2.cloudflarestorage.com"})
    if made:
        for day, price in PRICES:
            apps.get_model("storage", "HosterPrice").objects.create(
                hoster=hoster, valid_from=day, currency="USD", rate=RATE, gigabyte=1000 ** 3, per_gigabyte=price, free_gigabytes=10,
                per_million_writes=Decimal("4.5"), free_writes=1_000_000, per_million_reads=Decimal("0.36"), free_reads=10_000_000)


class Migration(migrations.Migration):
    dependencies = [("storage", "0007_hosters")]
    operations = [migrations.RunPython(seed, migrations.RunPython.noop)]
