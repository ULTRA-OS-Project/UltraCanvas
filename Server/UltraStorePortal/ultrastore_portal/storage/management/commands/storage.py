"""ultrastore-portal storage ...: the cloud storage from the command line.

    storage check               the bucket and its key, tried out: a small
                                object is stored, fetched and deleted, and
                                what a link must not allow is attempted
    storage maintain            uploads nobody finished ended, and the
                                objects of deleted files deleted that the
                                storage did not answer for (a daily timer)
    storage compare [--delete-unknown]
                                the bucket beside the portal's books: files
                                without an object, and objects nobody knows.
                                These are deleted only when asked: a portal
                                set up on another one's bucket knows none
"""

from django.core.management.base import BaseCommand, CommandError
from django.template.defaultfilters import filesizeformat

from ultrastore_portal.storage import files, objects


class Command(BaseCommand):
    help = "The cloud storage: its bucket, and the daily timer."

    def add_arguments(self, parser):
        sub = parser.add_subparsers(dest="what", required=True)
        sub.add_parser("check")
        sub.add_parser("maintain")
        sub.add_parser("compare").add_argument("--delete-unknown", action="store_true")

    def handle(self, *args, what: str, **options):
        if missing := objects.missing_settings():
            raise CommandError("There is no storage. Missing: " + ", ".join(missing))
        try:
            getattr(self, what)(**options)
        except objects.ObjectsError as failed:
            raise CommandError(str(failed)) from failed

    def check(self, **_):
        bucket = objects.bucket()
        if problems := bucket.problems():
            raise CommandError(f"{bucket.name} at {bucket.endpoint}:\n" + "\n".join("- " + problem for problem in problems))
        self.stdout.write(f"{bucket.name} at {bucket.endpoint}: stores, fetches and deletes, and holds a link to its one file and its size")

    def maintain(self, **_):
        done = files.maintain()
        self.stdout.write(f"{done['ended']} unfinished upload(s) ended, {done['deleted']} object(s) deleted, {done['waiting']} waiting")

    def compare(self, delete_unknown: bool, **_):
        found = files.compare(delete_unknown)
        self.stdout.write(f"{found.objects} object(s), {filesizeformat(found.bytes)}")
        self.stdout.write(f"{found.missing} file(s) without an object" + (": LOST, or deleted while this ran" if found.missing else ""))
        self.stdout.write(f"{found.unknown} object(s) nobody knows, {filesizeformat(found.unknown_bytes)}" + (
            f": {found.deleted} deleted" if delete_unknown else ". --delete-unknown deletes them" if found.unknown else ""))
