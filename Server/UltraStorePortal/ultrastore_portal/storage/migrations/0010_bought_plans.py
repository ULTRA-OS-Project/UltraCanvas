"""Every purchase made before knows its offer: until now a size was offered
once and never changed, so the size says which one it was."""

from django.db import migrations


def link(apps, schema_editor):
    purchases = apps.get_model("storage", "StoragePurchase").objects
    for pk, gigabytes in apps.get_model("storage", "StoragePlan").objects.values_list("pk", "gigabytes"):
        purchases.filter(plan__isnull=True, gigabytes=gigabytes).update(plan_id=pk)


class Migration(migrations.Migration):
    dependencies = [("storage", "0009_plan_days")]
    operations = [migrations.RunPython(link, migrations.RunPython.noop)]
