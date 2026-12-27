# The seller's tracking link, what the buyer was told of a parcel
# (shops/progress.py) and when the seller was reminded of it (selling.py).
# Goods that were bought without the basket had no delivery: they get one,
# without an address, as nobody is paid for a parcel that is not marked sent
# any more (billing/parcels.py) - and only a delivery can be marked.

from django.db import migrations, models


def deliveries_for_all(apps, schema_editor):
    Order, Delivery = apps.get_model("billing", "Order"), apps.get_model("shops", "Delivery")
    for order in Order.objects.filter(app__kind="goods", paid_at__isnull=False, delivery__isnull=True).iterator():
        Delivery.objects.create(order=order)


class Migration(migrations.Migration):

    dependencies = [
        ("billing", "0007_any_provider"),
        ("shops", "0002_picture_variants"),
    ]

    operations = [
        migrations.AddField(
            model_name="delivery",
            name="tracking_url",
            field=models.URLField(blank=True, max_length=500),
        ),
        migrations.AddField(
            model_name="delivery",
            name="news_at",
            field=models.DateTimeField(blank=True, editable=False, null=True),
        ),
        migrations.AddField(
            model_name="delivery",
            name="seen_at",
            field=models.DateTimeField(blank=True, editable=False, null=True),
        ),
        migrations.AddField(
            model_name="delivery",
            name="reminded_at",
            field=models.DateTimeField(blank=True, editable=False, null=True),
        ),
        migrations.RunPython(deliveries_for_all, migrations.RunPython.noop),
    ]
