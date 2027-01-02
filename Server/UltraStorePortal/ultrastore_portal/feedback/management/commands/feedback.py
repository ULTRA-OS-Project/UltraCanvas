"""ultrastore-portal feedback ...: the feedback service from the command line.

    feedback maintain   the help conversations solved long enough ago, emptied
                        (HELP_KEEP_DAYS; a daily timer); says how many
    feedback mail       what is new in the support mailboxes (MAILBOX_SUPPORT
                        and the others; a timer, every few minutes). Ends with 1
                        when one could not be read, or a mail in it
"""

import sys

from django.core.management.base import BaseCommand

from ultrastore_portal.feedback import conversations, mailboxes


class Command(BaseCommand):
    help = "Feedback: the daily maintenance, and the support mailboxes."

    def add_arguments(self, parser):
        sub = parser.add_subparsers(dest="what", required=True)
        sub.add_parser("maintain")
        sub.add_parser("mail")

    def handle(self, *args, what: str, **options):
        getattr(self, what)()

    def maintain(self):
        self.stdout.write(f"emptied: {conversations.maintain()} help conversation(s) past their time")

    def mail(self):
        found = mailboxes.read_all()
        if not found:
            self.stdout.write("no mailbox is set up (ULTRASTORE_PORTAL_MAILBOX_SUPPORT and the others)")
        wrong = False
        for name, said in found.items():
            wrong = wrong or isinstance(said, str) or bool(said[mailboxes.UNREADABLE])
            self.stdout.write(f"{name}: " + (said if isinstance(said, str) else ", ".join(f"{count} {what}" for what, count in said.items()) or "nothing new"))
        if wrong:
            sys.exit(1)
