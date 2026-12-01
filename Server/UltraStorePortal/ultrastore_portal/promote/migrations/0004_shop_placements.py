"""The placements the shops' pages ask by (shops/constants.py PLACEMENTS)
that 0002 did not seed: a front page, a search, a category list and a
product's page for every shop. Not open yet, as 0002 left the shops': the
operator opens a placement when its shop sells. Floors are starting
values, not decided prices."""

from decimal import Decimal

from django.db import migrations

PLANNED = "planned"
ROWS = [
    ("trade-home", "trade", "home", "On the front page", "The offer's own listing in a marked row.", 3, "0.20", PLANNED),
    ("trade-category", "trade", "category", "In category lists", "The offer's own listing at the top of its category.", 2, "0.30", PLANNED),
    ("trade-offer", "trade", "detail", "Beside similar offers", "The offer's own listing under \"Sponsored\" on an offer's page of its category.", 2, "0.30", PLANNED),
    ("video-search", "video", "search", "In search results", "The video's own card among the results of a search.", 2, "0.06", PLANNED),
    ("video-topic", "video", "category", "In topic lists", "The video's own card at the top of its topic.", 2, "0.05", PLANNED),
    ("music-genre", "music", "category", "In genre lists", "The album's or the podcast's own card at the top of its genre.", 2, "0.06", PLANNED),
    ("music-album", "music", "detail", "In Fans also like", "The album's or the podcast's own card beside another of its genre.", 2, "0.05", PLANNED),
    ("books-home", "books", "home", "On the front page", "The title's own card in a marked row.", 3, "0.06", PLANNED),
]


def seed(apps, schema_editor):
    Placement = apps.get_model("promote", "Placement")
    last = Placement.objects.order_by("-position").values_list("position", flat=True).first() or 0
    for offset, (key, area, page, name, shows, slots, floor, state) in enumerate(ROWS, start=1):
        Placement.objects.update_or_create(key=key, defaults={
            "area": area, "page": page, "name": name, "shows": shows, "slots": slots, "floor": Decimal(floor), "state": state, "position": last + offset})


def unseed(apps, schema_editor):
    apps.get_model("promote", "Placement").objects.filter(key__in=[row[0] for row in ROWS]).delete()


class Migration(migrations.Migration):
    dependencies = [("promote", "0003_console")]
    operations = [migrations.RunPython(seed, unseed)]
