"""ultrastore-portal shops ...: the shops from the command line.

    shops remind   the sellers whose parcels are not marked sent, reminded
                   by mail (part of the daily maintenance)
"""

from django.core.management.base import BaseCommand

from ultrastore_portal.shops import selling


class Command(BaseCommand):
    help = "The shops: the sellers reminded of parcels that wait to be sent."

    def add_arguments(self, parser):
        parser.add_subparsers(dest="what", required=True).add_parser("remind")

    def handle(self, *args, what: str, **options):
        self.stdout.write(f"{selling.remind()} seller(s) reminded of parcels to send")
