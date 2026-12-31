"""ultrastore-portal reviews maintain: the apps' ratings into the signed
catalog, for the stores that read it. A review does not publish a catalog by
itself - every machine would fetch a new one with each star - so the figures
there are a day old at most (a daily timer, store/upkeep.py)."""

from django.core.management.base import BaseCommand

from ultrastore_portal.store import catalog


class Command(BaseCommand):
    help = "Ratings and reviews: the daily maintenance."

    def add_arguments(self, parser):
        parser.add_subparsers(dest="what", required=True).add_parser("maintain")

    def handle(self, *args, **options):
        snapshot, new = catalog.publish_catalog()
        self.stdout.write(f"catalog {snapshot.sequence} published" if new else f"catalog {snapshot.sequence} has every rating")
