"""The portal's limits - so many times in a stretch of time, for one address
- are counted in the database (accounts/shield.py's `over`, web/utils.py's
too_many): the same whichever worker process answers, at most `limit` rows
for a name however hard it is asked, and a try that a request's rollback took
away counted again."""

from __future__ import annotations

import datetime as dt

from django.core.cache import cache
from django.db import transaction
from django.test import RequestFactory, TestCase
from django.utils import timezone

from ultrastore_portal.accounts import shield
from ultrastore_portal.accounts.models import Counted
from ultrastore_portal.web.utils import too_many


class LimitTests(TestCase):
    def ask(self, what: str = "report", limit: int = 3, seconds: int = 3600, key: str = "", address: str = "203.0.113.7") -> bool:
        return too_many(RequestFactory().get("/", REMOTE_ADDR=address), what, limit, seconds, key=key)

    def test_the_limit_is_the_limit_whichever_worker_answers(self):
        for _ in range(3):
            self.assertFalse(self.ask())
            cache.clear()                       # the next worker's memory knows nothing of it
        self.assertTrue(self.ask())
        # Another address, another thing, and the same thing at another account are other matters.
        self.assertFalse(self.ask(address="203.0.113.8"))
        self.assertFalse(self.ask("checkout"))
        self.assertFalse(self.ask(key="41"))
        self.assertFalse(self.ask(key="42"))

    def test_an_ipv6_address_is_counted_as_its_64(self):
        self.assertEqual(shield.place_of("203.0.113.7"), "203.0.113.7")
        self.assertEqual(shield.place_of("::ffff:203.0.113.7"), "203.0.113.7")
        self.assertEqual(shield.place_of("2001:db8:1:2:aaaa:bbbb:cccc:dddd"), "2001:db8:1:2::/64")
        self.assertEqual(shield.place_of("fe80::1%eth0"), "fe80::/64")
        self.assertEqual(shield.place_of("not an address"), "not an address")
        # One subscriber, a new address with every request: one asker.
        for n in range(3):
            self.assertFalse(self.ask(address=f"2001:db8:1:2::{n + 1:x}"))
        self.assertTrue(self.ask(address="2001:db8:1:2:ffff:ffff:ffff:ffff"))
        self.assertFalse(self.ask(address="2001:db8:1:3::1"))              # the subscriber next door
        # An IPv4 address is itself: its neighbour is another asker.
        for _ in range(3):
            self.assertFalse(self.ask("checkout"))
        self.assertTrue(self.ask("checkout"))
        self.assertFalse(self.ask("checkout", address="203.0.113.8"))
        self.assertTrue(self.ask("checkout", address="::ffff:203.0.113.7"))      # the same one, as IPv6 writes it

    def test_what_is_refused_leaves_no_row(self):
        for _ in range(50):
            self.ask()
        self.assertEqual(Counted.objects.filter(what="report").count(), 3)

    def test_the_window_moves_on(self):
        for _ in range(3):
            self.assertFalse(self.ask(seconds=900))
        self.assertTrue(self.ask(seconds=900))
        first = Counted.objects.filter(what="report").order_by("pk").first()
        Counted.objects.filter(pk=first.pk).update(at=timezone.now() - dt.timedelta(seconds=901))
        self.assertFalse(self.ask(seconds=900))         # the oldest is out of the window: one more
        self.assertTrue(self.ask(seconds=900))

    def test_neither_the_address_nor_the_key_is_kept_as_itself(self):
        self.ask(key="dana@example.org")
        row = Counted.objects.get(what="report")
        self.assertEqual(len(row.key), 64)
        self.assertNotIn("203.0.113.7", row.key)
        self.assertNotIn("dana", row.key)

    def test_a_long_name_fits_the_column_and_stays_its_own(self):
        long, longer = "a-limit-with-a-name-longer", "a-limit-with-a-name-longer-still"
        self.assertFalse(self.ask(long, limit=1))
        self.assertTrue(self.ask(long, limit=1))
        self.assertFalse(self.ask(longer, limit=1))      # the same 24 characters, another limit
        self.assertEqual(set(Counted.objects.values_list("what", flat=True)), {long[:24]})

    def test_old_rows_of_a_limit_go_now_and_then(self):
        past = timezone.now() - dt.timedelta(seconds=700)
        Counted.objects.bulk_create([Counted(what="promote-events", key=f"old {n}", at=past) for n in range(5)])
        Counted.objects.create(what="mail", key="a day's count", at=past)
        for n in range(256):                               # one of these rows has a number that 256 divides
            shield.over("promote-events", f"name {n}", 600, 600)
        self.assertFalse(Counted.objects.filter(what="promote-events", key__startswith="old").exists())
        self.assertEqual(Counted.objects.filter(what="promote-events").count(), 256)
        self.assertTrue(Counted.objects.filter(what="mail").exists())      # another limit's rows, with a window of their own

    def test_a_try_that_a_rollback_took_away_is_counted_again(self):
        class Refused(Exception):
            pass

        for _ in range(3):
            with shield.remembering() as counted:
                try:
                    with transaction.atomic():
                        self.assertFalse(self.ask("affiliate-apply"))
                        raise Refused
                except Refused:
                    gone = Counted.objects.filter(what="affiliate-apply").count()      # this try's row went with what else was written
                    shield.again(counted)
            self.assertEqual(Counted.objects.filter(what="affiliate-apply").count(), gone + 1)
        self.assertEqual(Counted.objects.filter(what="affiliate-apply").count(), 3)
        self.assertTrue(self.ask("affiliate-apply"))
        # Outside such a request nothing is remembered, and nothing counted twice.
        self.assertFalse(self.ask("checkout"))
        self.assertEqual(Counted.objects.filter(what="checkout").count(), 1)
