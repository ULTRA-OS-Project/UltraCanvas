"""One account's storage in the operator's hands: who keeps how much, an
amount for one account, and an account that stores nothing new."""

from __future__ import annotations

import datetime as dt
from decimal import Decimal

from django.core import mail
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.storage import accounts, files, services
from ultrastore_portal.storage.models import AccountStorage, StoredContent
from ultrastore_portal.store.models import AuditEntry

from .test_portal import PASSWORD, User
from .test_storage import GB, StorageCase
from .test_storage_files import FilesCase, follow


class AmountTests(StorageCase):
    def give(self, gigabytes="200", until="", why="Tests ChatCube", user=None) -> None:
        accounts.set_amount(user or self.carl, gigabytes, until, why, self.operator)

    def limits(self) -> tuple[int, int]:
        """What the account's application reads: the limit, and what it has without paying."""
        mine = self.mine()
        return mine["limit_bytes"] / GB, mine["free_bytes"] / GB

    def test_an_amount_takes_the_place_of_the_free_one(self):
        self.give("200")
        self.assertEqual(self.limits(), (200, 200))
        self.give("0,5")                                              # less than everybody has, too
        self.assertEqual(self.limits(), (0.5, 0.5))
        self.give("0")
        self.assertEqual(self.limits(), (0, 0))
        self.assertEqual(self.mine(self.operator)["limit_bytes"], 5 * GB)   # nobody else's
        accounts.clear_amount(self.carl, "The test is over", self.operator)
        self.assertEqual(self.limits(), (5, 5))
        self.assertFalse(AccountStorage.objects.exists())

    def test_it_ends_after_its_last_day(self):
        today = timezone.localdate()
        self.give("200", today.isoformat())
        self.assertEqual(self.limits(), (200, 200))
        self.on_day(today + dt.timedelta(days=1))
        self.assertEqual(self.limits(), (5, 5))

    def test_what_is_paid_for_is_not_taken_away(self):
        self.offer(100)
        self.bought(100)
        self.give("1")
        self.assertEqual(self.limits(), (100, 1))
        self.give("300")
        self.assertEqual(self.limits(), (300, 300))

    def test_an_offer_that_gives_no_more_is_not_shown(self):
        small, large = self.offer(100), self.offer(500)
        self.give("200")
        self.assertEqual((services.offers(), services.offers(self.carl)), ([small, large], [large]))
        with self.assertRaisesMessage(services.Refused, "not offered"):
            services.buy(self.carl, small, "monthly")
        self.sign_in("carl@example.org")
        self.assertEqual([self.client.get(f"/storage/{size}/monthly/").status_code for size in (100, 500)], [404, 200])
        self.assertContains(self.client.get("/storage/"), "has <b>200 GB</b>, free")
        self.give("1")                                                # less than everybody has: what everybody is not offered is not offered
        self.assertEqual(services.offers(self.carl), [small, large])

    def test_what_is_not_an_amount_is_refused(self):
        yesterday = (timezone.localdate() - dt.timedelta(days=1)).isoformat()
        for gigabytes, until, why, says in (("", "", "x", "number of gigabytes"), ("-1", "", "x", "number of gigabytes"), ("NaN", "", "x", "number of gigabytes"),
                                            ("1000001", "", "x", "number of gigabytes"), ("0.001", "", "x", "two decimals"), ("5", "31.12.2027", "x", "YYYY-MM-DD"),
                                            ("5", "2027-02-30", "x", "YYYY-MM-DD"), ("5", yesterday, "x", "passed already"), ("5", "", "  ", "Say why"), ("5", "", "x" * 201, "at most 200")):
            with self.subTest(gigabytes=gigabytes, until=until), self.assertRaisesMessage(services.Refused, says):
                self.give(gigabytes, until, why)
        with self.assertRaisesMessage(services.Refused, "no amount of its own"):
            accounts.clear_amount(self.carl, "x", self.operator)
        self.assertFalse(AccountStorage.objects.exists())

    def test_the_overview_reckons_the_limit_as_the_account_has_it(self):
        """It is said twice, in SQL and in Python: both say the same."""
        today = timezone.localdate()
        self.offer(100)
        people = {name: User.objects.create_user(f"{name}@example.org", PASSWORD, email_verified=True)
                  for name in ("nothing", "more", "less", "none", "over_with", "pays", "pays_more", "refunded", "ran_out")}
        self.give("250.5", user=people["more"])
        self.give("0.25", user=people["less"])
        self.give("0", user=people["none"])
        self.give("250", today.isoformat(), user=people["over_with"])
        AccountStorage.objects.filter(user=people["over_with"]).update(until=today - dt.timedelta(days=1))
        for name in ("pays", "pays_more", "refunded", "ran_out"):
            order = self.bought(100, user=people[name])
            if name == "refunded":
                order.revoked_at = timezone.now()
            if name == "ran_out":
                order.valid_until = today - dt.timedelta(days=1)
            order.save()
        self.give("300", user=people["pays_more"])
        rows = {row.email.split("@")[0]: row for row in accounts.overview(search="example.org")}
        for name, person in people.items():
            with self.subTest(name):
                self.assertEqual(rows[name].limit, files.usage(person).limit)
        self.assertEqual({name: rows[name].limit / GB for name in people}, {
            "nothing": 5, "more": 250.5, "less": 0.25, "none": 0, "over_with": 5, "pays": 100, "pays_more": 300, "refunded": 5, "ran_out": 5})
        self.assertEqual({name for name in people if rows[name].has_own}, {"more", "less", "none", "pays_more"})


class AccountsPageTests(StorageCase):
    def setUp(self):
        super().setUp()
        self.dora = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.page = f"/operator/storage/accounts/{self.carl.pk}/"

    def keeps(self, user, size: int, state=StoredContent.KEPT) -> None:
        StoredContent.objects.create(user=user, size=size, state=state, slot=f"{user.pk}/{size}", name="Tax return.pdf", link_until=timezone.now())

    def emails(self, **asked) -> list[str]:
        return [row.email.split("@")[0] for row in accounts.overview(**asked)]

    def staff(self, role: str) -> None:
        self.operator.operator_roles = [role]
        self.operator.save(update_fields=["operator_roles"])

    def test_who_keeps_the_most_is_first(self):
        self.keeps(self.carl, 2 * GB)
        self.keeps(self.dora, 4 * GB)
        self.keeps(self.dora, GB, StoredContent.UPLOADING)            # counts, and is no file yet
        self.keeps(self.dora, 90 * GB, StoredContent.GONE)            # does not
        self.assertEqual(self.emails(), ["dora", "carl"])
        first = accounts.overview()[0]
        self.assertEqual((first.used, first.kept), (5 * GB, 1))
        self.assertEqual((self.emails(show="nearly"), self.emails(show="over")), (["dora"], []))
        services.set_setting("free_gb", "3", self.operator)
        self.assertEqual((self.emails(show="nearly"), self.emails(show="over")), ([], ["dora"]))
        self.assertEqual(self.emails(search="oper"), ["operator"])    # keeps nothing, and is found
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/storage/accounts/")
        self.assertContains(page, "Over the limit", count=1)
        self.assertNotContains(page, "an amount of their own")
        self.assertNotContains(page, "Tax return")
        self.assertNotContains(self.client.get(self.page), "Tax return")

    def test_the_operator_sets_an_amount_and_takes_it_back(self):
        self.sign_in("operator@example.org")
        self.post(self.page, {"action": "amount", "gigabytes": "200", "until": "2099-12-31", "why": "Tests ChatCube"})
        page = self.client.get(self.page)
        self.assertContains(page, "200 GB, an amount of its own until 31 December 2099 (everybody has 5 GB)")
        self.assertContains(page, 'name="gigabytes" value="200"')
        self.assertContains(page, "200 GB until 2099-12-31: Tests ChatCube")
        self.assertContains(self.client.get("/operator/storage/accounts/?show=own"), "an amount of their own until 31 Dec 2099")
        entry = AuditEntry.objects.get(action="storage.account.amount")
        self.assertEqual((entry.actor, entry.target, entry.detail["message"]), (self.operator, str(self.carl.pk), "Tests ChatCube"))
        self.assertContains(self.post(self.page, {"action": "amount", "gigabytes": "a lot", "why": "x"}, follow=True), "The amount is a number of gigabytes")
        self.post(self.page, {"action": "no_amount", "why": "The test is over"})
        self.assertEqual(services.base_gigabytes(self.carl), 5)
        self.assertEqual(self.client.post(self.page, {"action": "erase"}).status_code, 404)
        self.assertEqual(self.client.get("/operator/storage/accounts/999999/").status_code, 404)

    def test_each_role_changes_what_is_its_own(self):
        self.sign_in("operator@example.org")
        amount, stop = {"action": "amount", "gigabytes": "9", "why": "x"}, {"action": "stop", "why": "x"}
        for role, may_amount, may_stop in (("auditor", False, False), ("reviewer", False, False), ("support", False, True), ("admin", True, True)):
            with self.subTest(role):
                AccountStorage.objects.all().delete()
                self.staff(role)
                page = self.client.get(self.page)
                if role == "reviewer":   # opens no person's page at all
                    self.assertEqual((page.status_code, self.client.post(self.page, stop).status_code), (403, 403))
                    continue
                self.assertEqual(("Set it</button>" in page.content.decode(), "Stop new files</button>" in page.content.decode()), (may_amount, may_stop))
                self.post(self.page, amount)
                self.assertEqual(services.base_gigabytes(self.carl) == 9, may_amount)
                self.post(self.page, stop)
                self.assertEqual(services.stopped(self.carl), "x" if may_stop else "")

    def test_it_is_the_staffs_page(self):
        self.sign_in("carl@example.org")
        self.assertEqual([self.client.get(path).status_code for path in ("/operator/storage/accounts/", self.page)], [403, 403])
        self.assertEqual(self.client.post(self.page, {"action": "amount", "gigabytes": "9", "why": "x"}).status_code, 403)

    def test_a_long_list_comes_in_pages(self):
        for number in range(55):
            self.keeps(User.objects.create_user(f"p{number}@example.org", PASSWORD), GB)
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/storage/accounts/"), "Page 1 of 2")
        with self.assertNumQueries(self.queries_of("/operator/storage/accounts/?page=2")):   # not one more for every account
            self.client.get("/operator/storage/accounts/")

    def queries_of(self, path: str) -> int:
        from django.db import connection
        from django.test.utils import CaptureQueriesContext
        with CaptureQueriesContext(connection) as queries:
            self.client.get(path)
        return len(queries)


class StoppedTests(FilesCase):
    def stop(self, why="Sells copies of films <again> & again") -> None:
        with self.captureOnCommitCallbacks(execute=True):
            accounts.stop(self.carl, why, self.operator)

    def test_a_stopped_account_stores_nothing_new_and_keeps_what_it_has(self):
        self.store("/a.txt")
        self.stop()
        refused = self.ask("upload", 423, path="/b.txt", size=1)
        self.assertEqual(refused["error"], "stopped")
        self.assertIn("Sells copies of films", refused["error_description"])
        self.ask("upload", 423, path="/a.txt", size=1)               # nor in the place of a file
        self.assertEqual(self.fetch("/a.txt"), b"hello")
        self.ask("move", **{"from": "/a.txt", "to": "/c.txt"})
        self.ask("delete", path="/c.txt")
        with self.captureOnCommitCallbacks(execute=True):
            accounts.allow(self.carl, "Cleared up", self.operator)
        self.store("/b.txt")
        self.assertFalse(AccountStorage.objects.exists())

    def test_what_was_on_its_way_does_not_arrive(self):
        link = self.ask("upload", path="/late.txt", size=5)
        self.stop()
        follow(link, b"hello")
        self.assertEqual(self.ask("finish", 409, upload=link["upload"])["error"], "upload_ended")
        self.assertEqual((self.names(), self.used()), ([], 0))

    def test_the_person_is_told_and_buys_nothing(self):
        plan = self.offer()
        self.stop()
        self.assertEqual((mail.outbox[-1].to, mail.outbox[-1].subject), (["carl@example.org"], "UltraStore: your cloud storage takes no new files"))
        self.assertIn("The reason: Sells copies of films <again> & again", mail.outbox[-1].body)
        self.assertIn("/storage/", mail.outbox[-1].body)
        self.assertIn("by mail to support@ultraos.eu.", mail.outbox[-1].body)
        self.assertRegex(mail.outbox[-1].body, r"answer us here:\n\nhttp\S+/help/[\w-]+/\n")
        self.assertEqual(mail.outbox[-1].reply_to, ["support@ultraos.eu"])
        self.sign_in("carl@example.org")
        page = self.client.get("/storage/")
        self.assertContains(page, "stores nothing new at the moment")
        self.assertContains(page, "mailto:support@ultraos.eu")
        self.assertContains(page, "Sells copies of films &lt;again&gt; &amp; again")
        self.assertNotContains(page, "/storage/100/monthly/")
        self.assertEqual(self.client.get("/storage/100/monthly/").status_code, 404)
        with self.assertRaisesMessage(services.Refused, "cannot buy storage"):
            services.buy(self.carl, plan, "monthly")
        with self.captureOnCommitCallbacks(execute=True):
            accounts.allow(self.carl, "Cleared up", self.operator)
        self.assertEqual(mail.outbox[-1].subject, "UltraStore: your cloud storage takes new files again")
        self.assertNotIn("Cleared up", mail.outbox[-1].body)          # that one is the audit log's
        self.assertContains(self.client.get("/storage/"), "/storage/100/monthly/")

    def test_stopping_and_an_amount_are_two_things(self):
        accounts.set_amount(self.carl, "200", "", "x", self.operator)
        self.stop()
        with self.assertRaisesMessage(services.Refused, "stopped already"):
            accounts.stop(self.carl, "x", self.operator)
        accounts.clear_amount(self.carl, "x", self.operator)
        self.assertTrue(services.stopped(self.carl))
        accounts.set_amount(self.carl, "200", "", "x", self.operator)
        accounts.allow(self.carl, "x", self.operator)
        self.assertEqual((services.stopped(self.carl), services.base_gigabytes(self.carl)), ("", Decimal(200)))
        with self.assertRaisesMessage(services.Refused, "not stopped"):
            accounts.allow(self.carl, "x", self.operator)

    def test_it_goes_with_the_account(self):
        self.stop()
        with self.captureOnCommitCallbacks(execute=True):
            closure.erase(self.carl)
        self.assertFalse(AccountStorage.objects.exists())
        self.carl.refresh_from_db()
        with self.assertRaisesMessage(services.Refused, "erased"):
            accounts.stop(self.carl, "x", self.operator)
        self.assertNotIn(self.carl.pk, [row.pk for row in accounts.overview(search="erased")])
