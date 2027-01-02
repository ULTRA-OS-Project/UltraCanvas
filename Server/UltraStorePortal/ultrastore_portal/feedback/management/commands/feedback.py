"""ultrastore-portal feedback ...: the feedback service from the command line.

    feedback maintain   the help conversations solved long enough ago, emptied
                        (HELP_KEEP_DAYS; a daily timer); says how many
"""

from django.core.management.base import BaseCommand

from ultrastore_portal.feedback import conversations


class Command(BaseCommand):
    help = "Feedback: the daily maintenance."

    def add_arguments(self, parser):
        sub = parser.add_subparsers(dest="what", required=True)
        sub.add_parser("maintain")

    def handle(self, *args, what: str, **options):
        getattr(self, what)()

    def maintain(self):
        self.stdout.write(f"emptied: {conversations.maintain()} help conversation(s) past their time")
