"""ultrastore-portal maintain: what the store has to do by itself, in one
run (store/upkeep.py). The timers in deploy/ start it.

    maintain             every day: recurring payments ended, payouts that
                         waited made up, commissions approved and holdbacks
                         released, sellers reminded of parcels to send,
                         accounts erased, uploads and old rows tidied up
    maintain --monthly   last month's payouts, publishers' and affiliates',
                         made out for the operator to pay

Safe to run again. It ends with an error when a part failed, after the
others are done, so that systemd shows the run as failed.
"""

from django.core.management.base import BaseCommand, CommandError

from ultrastore_portal.store import upkeep


class Command(BaseCommand):
    help = "The daily maintenance of everything, or the monthly payouts: what the timers start."

    def add_arguments(self, parser):
        parser.add_argument("--monthly", action="store_true", help="last month's payouts instead of the daily maintenance")

    def handle(self, *args, monthly: bool = False, **options):
        if failed := upkeep.run(upkeep.MONTHLY if monthly else upkeep.DAILY, self.stdout.write):
            raise CommandError("Failed: " + ", ".join(failed) + ". Everything else is done; the reason is in the log above.")
