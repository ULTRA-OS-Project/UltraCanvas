# What UltraVerify answers (age_16, age_18, verified_name, organisations) and
# the scope of its application (verify): the least check a service accepts,
# and the applications' own client, "ultraaccount", allowed to ask for the
# latter - when its scopes are still the ones 0005_purchases_scope left it
# with; an installation that set others keeps them.

from django.db import migrations, models

BEFORE = "openid profile email offline_access recovery_keys cloud_storage affiliate purchases"
AFTER = BEFORE + " verify"


def allow(apps, schema_editor):
    apps.get_model("identity", "Client").objects.filter(client_id="ultraaccount", scopes=BEFORE).update(scopes=AFTER)


def withdraw(apps, schema_editor):
    apps.get_model("identity", "Client").objects.filter(client_id="ultraaccount", scopes=AFTER).update(scopes=BEFORE)


class Migration(migrations.Migration):

    dependencies = [
        ("identity", "0005_purchases_scope"),
    ]

    operations = [
        migrations.AddField(
            model_name="client",
            name="verify_least",
            field=models.CharField(
                choices=[
                    ("seen", "Seen: a picture of a document"),
                    ("met", "Met: a video call"),
                    ("proven", "Proven: a wallet"),
                ],
                default="met",
                help_text="For age_16, age_18, verified_name and organisations. A weaker check is answered like none.",
                max_length=8,
                verbose_name="the least UltraVerify check it accepts",
            ),
        ),
        migrations.AlterField(
            model_name="client",
            name="scopes",
            field=models.CharField(
                default="openid profile email",
                help_text="What the service may ask for: openid profile email offline_access recovery_keys cloud_storage purchases affiliate verify age_16 age_18 verified_name organisations.",
                max_length=200,
            ),
        ),
        migrations.RunPython(allow, withdraw),
    ]
