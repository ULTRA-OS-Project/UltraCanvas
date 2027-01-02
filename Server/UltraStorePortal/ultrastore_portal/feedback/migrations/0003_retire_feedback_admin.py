"""UltraFeedback Admin is no longer shipped: UltraAdminSupport has what it
did. Where the product list already names it, it is kept for its old items
and offered for no new one."""
from django.db import migrations


def retire(apps, schema_editor) -> None:
    products = apps.get_model("feedback", "Product").objects.using(schema_editor.connection.alias)
    products.filter(product_id="app.ultrafeedbackadmin").update(retired=True)


class Migration(migrations.Migration):

    dependencies = [
        ("feedback", "0002_help"),
    ]

    operations = [
        migrations.RunPython(retire, migrations.RunPython.noop),
    ]
