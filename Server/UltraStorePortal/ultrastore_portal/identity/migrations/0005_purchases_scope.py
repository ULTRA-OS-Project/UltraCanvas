# The scope of what a person bought (api/parcels.py), and the applications'
# own client, "ultraaccount", allowed to ask for it - when its scopes are
# still the ones 0004_affiliate_scope left it with; an installation that set
# others keeps them. A person signed in before is asked again by the store
# app: the session they have was granted without it.

from django.db import migrations, models

BEFORE = "openid profile email offline_access recovery_keys cloud_storage affiliate"
AFTER = BEFORE + " purchases"


def allow(apps, schema_editor):
    apps.get_model("identity", "Client").objects.filter(client_id="ultraaccount", scopes=BEFORE).update(scopes=AFTER)


def withdraw(apps, schema_editor):
    apps.get_model("identity", "Client").objects.filter(client_id="ultraaccount", scopes=AFTER).update(scopes=BEFORE)


class Migration(migrations.Migration):

    dependencies = [
        ("identity", "0004_affiliate_scope"),
    ]

    operations = [
        migrations.AlterField(
            model_name="client",
            name="scopes",
            field=models.CharField(
                default="openid profile email",
                help_text="What the service may ask for: openid profile email offline_access recovery_keys cloud_storage affiliate purchases.",
                max_length=200,
            ),
        ),
        migrations.RunPython(allow, withdraw),
    ]
