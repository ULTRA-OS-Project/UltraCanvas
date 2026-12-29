"""The offers the cloud storage starts with, beside the 5 GB everybody has
(decided 2026-12-29). By the month alone; a price a year, and every other
change, is the operator's on /operator/storage/.

A portal that has an offer of one of these sizes already keeps it as it is:
its price is one the operator set there."""

from decimal import Decimal

from django.db import migrations

ROWS = [
    # gigabytes, name, euros a month
    (20, "Mini", "0.99"),
    (100, "Basic", "2.49"),
    (500, "Plus", "9.99"),
    (1024, "Premium", "19.99"),
    (2048, "Business", "35.99"),
    (10240, "Business Pro", "149.99"),
]


def seed(apps, schema_editor):
    StoragePlan = apps.get_model("storage", "StoragePlan")
    for gigabytes, title, monthly in ROWS:
        StoragePlan.objects.get_or_create(gigabytes=gigabytes, defaults={"title": title, "monthly": Decimal(monthly)})


class Migration(migrations.Migration):
    dependencies = [("storage", "0005_offer_names")]
    operations = [migrations.RunPython(seed, migrations.RunPython.noop)]
