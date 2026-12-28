"""The games shop's own places. Its pages showed what the app store's
category list sold (`store-category`); they ask by `games-home` and
`games-genre` now, so those two are open where they were still *not open
yet*, and a campaign for a game that ticked the category list is ticked for
them too: it stays where it was. Neither costs more than the list it was
sold as, and nothing is opened that the operator switched off."""

from django.db import migrations

PLACES = ("games-home", "games-genre")


def open_them(apps, schema_editor):
    Placement = apps.get_model("promote", "Placement")
    Campaign = apps.get_model("promote", "Campaign")
    was = Placement.objects.filter(key="store-category").first()
    if was is None or was.state != "open":
        return   # the games shop carried no advertisement
    Placement.objects.filter(key__in=PLACES, state="planned").update(state="open")
    places = list(Placement.objects.filter(key__in=PLACES))
    for campaign in Campaign.objects.filter(placements=was, app__category="games", app__kind="app"):
        campaign.placements.add(*places)


def leave(apps, schema_editor):
    """Back: the places stay as they are; the earlier pages do not ask by them."""


class Migration(migrations.Migration):
    dependencies = [("promote", "0006_direct_ads"), ("store", "0010_advertiser_only")]
    operations = [migrations.RunPython(open_them, leave)]
