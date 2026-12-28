"""A campaign for a product that was made before products' ads were looked
at joins the operator's list: it is shown once it is confirmed. (No place
of the products' shops was open until then, so none has been shown.)"""

from django.db import migrations

PRODUCTS = ("goods", "offer", "video", "album", "podcast", "ebook", "audiobook")


def wait(apps, schema_editor):
    Campaign, CampaignReview = apps.get_model("promote", "Campaign"), apps.get_model("promote", "CampaignReview")
    for campaign in Campaign.objects.filter(app__kind__in=PRODUCTS, review__isnull=True).exclude(state="ended"):
        CampaignReview.objects.create(campaign=campaign)


class Migration(migrations.Migration):
    dependencies = [("promote", "0008_product_ads"), ("store", "0010_advertiser_only")]
    operations = [migrations.RunPython(wait, migrations.RunPython.noop)]
