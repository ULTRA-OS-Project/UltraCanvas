"""What was in a shop before products were looked at first stays its
merchant's: published now or before, it counts as released and does not
wait when it is published again."""

from django.db import migrations
from django.db.models import F


def known(apps, schema_editor):
    Product = apps.get_model("shops", "Product")
    Product.objects.filter(published_at__isnull=False, confirmed_at__isnull=True).update(confirmed_at=F("published_at"))
    for product in Product.objects.filter(confirmed_at__isnull=True, app__first_published__isnull=False).select_related("app"):
        product.confirmed_at = product.app.first_published
        product.save(update_fields=["confirmed_at"])


class Migration(migrations.Migration):
    dependencies = [("shops", "0003_product_review")]
    operations = [migrations.RunPython(known, migrations.RunPython.noop)]
