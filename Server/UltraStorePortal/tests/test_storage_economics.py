"""What the cloud storage earns and costs: what is written down day by day,
the hosters and their prices, the figures of a range reckoned by hand, and
who may see and change them."""

from __future__ import annotations

import datetime as dt
from decimal import Decimal

from django.db import connection
from django.test import override_settings
from django.test.utils import CaptureQueriesContext
from django.utils import timezone

from ultrastore_portal.accounts import operators
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payment
from ultrastore_portal.billing.providers import Report
from ultrastore_portal.storage import economics, files, hosters, services
from ultrastore_portal.storage.models import HosterPrice, StorageDay, StorageHoster, StoredContent, StoredItem
from ultrastore_portal.store.models import App, AuditEntry, Publisher

from .test_portal import PASSWORD, User
from .test_storage import CONNECTED, StorageCase
from .test_storage_files import FilesCase

G = 1000 ** 3
R2 = {**CONNECTED, "STORAGE_ENDPOINT": "https://0123456789abcdef.r2.cloudflarestorage.com"}
D = dt.date


def at_noon(day: dt.date) -> dt.datetime:
    return dt.datetime.combine(day, dt.time(12), tzinfo=dt.timezone.utc)


class BooksCase(StorageCase):
    """A hoster of round numbers in the place of Cloudflare: 30 euros a
    month for a thousand gigabytes, ten of them free."""

    storage = R2

    def setUp(self):
        super().setUp()
        self.r2 = StorageHoster.objects.get(name="Cloudflare R2")
        self.r2.prices.all().delete()
        self.price(self.r2, D(2026, 1, 1), per_gigabyte="0.03", free_gigabytes="10")

    def on_day(self, day: dt.date):
        """Today is this day; the day of a moment stays its own."""
        original = timezone.localdate
        self.addCleanup(setattr, timezone, "localdate", original)
        timezone.localdate = lambda value=None, zone=None: day if value is None else original(value, zone)

    def price(self, hoster, day, currency="EUR", gigabyte=G, **amounts) -> HosterPrice:
        return hosters.save_price(hoster, day, currency, gigabyte, amounts, self.operator)

    def kept(self, day: dt.date, gigabytes=None, hoster=None, **counts) -> None:
        StorageDay.objects.create(hoster=hoster or self.r2, day=day, bytes=None if gigabytes is None else gigabytes * G, **counts)

    def subscriber(self, name: str, begin: dt.date, gigabytes=100, pricing="monthly", months=1) -> Order:
        """An account that has paid since this day, its periods over after so many months."""
        user = User.objects.filter(email=name + "@example.org").first() or User.objects.create_user(name + "@example.org", PASSWORD, email_verified=True)
        order = self.bought(gigabytes, pricing, user)
        self.moved(order.payments.get(), begin)
        for number in range(1, months):
            with self.captureOnCommitCallbacks(execute=True):
                billing.apply(billing.test_report(order, Report.RENEWED, payment=f"{order.public_id}-{number}"))
            self.moved(order.payments.get(provider_transaction=f"{order.public_id}-{number}"), begin + dt.timedelta(days=30 * number))
        Order.objects.filter(pk=order.pk).update(paid_at=at_noon(begin), valid_until=begin + dt.timedelta(days=(365 if pricing == "yearly" else 30) * months - 1))
        order.refresh_from_db()
        return order

    @staticmethod
    def moved(payment: Payment, day: dt.date, **changed) -> None:
        Payment.objects.filter(pk=payment.pk).update(at=at_noon(day), **changed)


class WrittenDownTests(FilesCase):
    def today(self) -> StorageDay:
        return StorageDay.objects.get(day=timezone.localdate())

    def test_requests_are_counted_as_they_are_made_possible(self):
        self.store("/a", b"hello")
        self.fetch("/a")
        self.fetch("/a")
        row = self.today()
        self.assertEqual((row.writes, row.reads, row.bytes_out, row.bytes), (1, 3, 10, None))   # one looked whether it arrived
        link = self.ask("upload", path="/b", size=5)
        self.ask("finish", 409, upload=link["upload"])                                          # never arrived
        self.ask("download", 404, path="/c")
        self.assertEqual((self.today().writes, self.today().reads), (1, 3))

    def test_a_shared_file_is_counted_too(self):
        services.set_setting("chatcube_free_mb", "10", self.operator)
        self.store("/a", b"hello")
        word = self.ask("share", path="/a")["share"]
        self.ask("shared", share=word, headers={})
        self.assertEqual((self.today().reads, self.today().bytes_out), (2, 5))

    def test_the_timer_writes_down_what_is_kept(self):
        self.store("/a", b"hello")
        self.ask("upload", path="/b", size=1000)     # on its way: no hoster has it yet
        files.maintain()
        row = self.today()
        self.assertEqual((row.bytes, row.files, row.accounts, row.writes), (5, 1, 1, 1))
        self.store("/c", b"hello, too")
        files.maintain()
        self.assertEqual((self.today().bytes, StorageDay.objects.count()), (15, 1))

    def test_a_hoster_nobody_entered_goes_by_its_address(self):
        files.maintain()
        self.assertEqual((self.today().hoster.name, self.today().hoster.address), ("127.0.0.1", "127.0.0.1"))
        hosters.save_hoster("Our own", "127.0.0.1", self.operator, self.today().hoster)
        files.maintain()
        self.assertEqual((StorageDay.objects.count(), self.today().hoster.name), (1, "Our own"))


class HosterTests(BooksCase):
    def test_the_endpoint_says_whose_bucket_it_is(self):
        self.assertEqual(hosters.in_use(), self.r2)
        eu = hosters.save_hoster("Cloudflare R2, EU", "eu.r2.cloudflarestorage.com", self.operator)
        self.assertEqual(hosters.in_use(), self.r2)
        with override_settings(STORAGE_ENDPOINT="https://0123.eu.r2.cloudflarestorage.com"):
            self.assertEqual(hosters.in_use(), eu)     # the longer address is the closer one
        with override_settings(STORAGE_ENDPOINT="https://notr2.cloudflarestorage.com"):
            self.assertEqual(hosters.in_use().name, "notr2.cloudflarestorage.com")
        with override_settings(STORAGE_SECRET_ACCESS_KEY=""):
            self.assertIsNone(hosters.in_use())

    def test_a_price_is_the_days(self):
        self.price(self.r2, D(2027, 1, 1), per_gigabyte="0.04")
        prices = hosters.Prices()
        self.assertEqual([prices.on(self.r2.pk, day) and prices.on(self.r2.pk, day).per_gigabyte for day in (D(2025, 12, 31), D(2026, 1, 1), D(2026, 12, 31), D(2027, 1, 1))],
                         [None, Decimal("0.03"), Decimal("0.03"), Decimal("0.04")])
        self.price(self.r2, D(2027, 1, 1), per_gigabyte="0,05")     # the same day again corrects it
        self.assertEqual((self.r2.prices.count(), self.r2.prices.first().per_gigabyte), (2, Decimal("0.05")))
        entry = AuditEntry.objects.filter(action="storage.hoster_price", actor=self.operator).first()
        self.assertIn("2027-01-01", str(entry.detail))

    def test_what_is_no_price_is_refused(self):
        for changed, why in (({"currency": "euro"}, "three letters"), ({"gigabyte": 1000}, "A gigabyte has"), ({"per_gigabyte": "-1"}, "price of a gigabyte"),
                             ({"per_gigabyte": "NaN"}, "price of a gigabyte"), ({"per_gigabyte": "0.0000001"}, "at most 6 digits"), ({"free_writes": "1.5"}, "a whole one"),
                             ({"rate": "0.0"}, "more than 0"), ({"rate": "1.1"}, "is 1"), ({"monthly": "1e9"}, "fixed amount")):
            with self.assertRaisesMessage(services.Refused, why):
                self.price(self.r2, D(2027, 1, 1), **changed)
        self.assertEqual(self.r2.prices.count(), 1)

    def test_a_hoster_that_kept_files_stays(self):
        self.kept(D(2026, 11, 1), 1)
        with self.assertRaisesMessage(services.Refused, "Files were kept there"):
            hosters.delete_hoster(self.r2, self.operator)
        for name, address, why in (("", "", "needs a name"), ("cloudflare r2", "", "already"), ("Other", "https://x.example/", "no https"),
                                   ("Other", "r2.cloudflarestorage.com", "has this address already")):
            with self.assertRaisesMessage(services.Refused, why):
                hosters.save_hoster(name, address, self.operator)


class FirstHosterTests(StorageCase):
    storage = R2

    def test_cloudflare_is_there_with_its_prices(self):
        prices = hosters.Prices()
        last_year, next_year = (prices.on(hosters.in_use().pk, day) for day in (D(2026, 12, 31), D(2027, 1, 1)))
        self.assertEqual((last_year.per_gigabyte, next_year.per_gigabyte), (Decimal("0.015"), Decimal("0.0185")))
        for price in (last_year, next_year):
            self.assertEqual((price.currency, price.free_gigabytes, price.per_million_writes, price.free_writes, price.per_million_reads, price.free_reads, price.per_gigabyte_out),
                             ("USD", 10, Decimal("4.5"), 10 ** 6, Decimal("0.36"), 10 ** 7, 0))


class CostTests(BooksCase):
    def setUp(self):
        super().setUp()
        self.on_day(D(2026, 12, 29))

    def cost(self, begin, end, name="Cloudflare R2") -> dict:
        return next(row for row in economics.figures(begin, end)["hosters"] if row["name"] == name)

    def test_a_month_of_a_hundred_gigabytes(self):
        self.kept(D(2026, 11, 1), 110)      # and no timer ran after that
        row = self.cost(D(2026, 11, 1), D(2026, 11, 30))
        self.assertEqual((row["storage"], row["total"], row["average_bytes"], row["priced"]), ("3.00", "3.00", 110 * G, True))
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 10))["total"], "1.00")       # ten days of thirty
        self.assertEqual(self.cost(D(2026, 11, 11), D(2026, 11, 20))["total"], "1.00")      # what is kept is known from the days before

    def test_the_price_and_the_amount_of_each_day_count(self):
        self.kept(D(2026, 11, 1), 110)
        self.kept(D(2026, 11, 16), 210)
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 30))["total"], "4.50")       # half a month 3.00, half a month 6.00
        self.price(self.r2, D(2026, 11, 16), per_gigabyte="0.06", free_gigabytes="10")
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 30))["total"], "7.50")
        self.price(self.r2, D(2026, 11, 16), currency="USD", rate="2", per_gigabyte="0.06", free_gigabytes="10")
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 30))["total"], "4.50")

    def test_a_gigabyte_may_be_the_binary_one(self):
        self.price(self.r2, D(2026, 11, 1), gigabyte=1024 ** 3, per_gigabyte="0.03")
        StorageDay.objects.create(hoster=self.r2, day=D(2026, 11, 1), bytes=100 * 1024 ** 3)
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 30))["total"], "3.00")

    def test_what_a_month_has_free_of_requests_is_used_up_once(self):
        self.price(self.r2, D(2026, 11, 1), per_million_writes="5", free_writes="1000000", per_million_reads="1", per_gigabyte_out="0.1", free_gigabytes_out="1")
        self.kept(D(2026, 11, 5), writes=600_000, reads=1_000_000, bytes_out=G)
        self.kept(D(2026, 11, 20), writes=600_000, bytes_out=2 * G)
        self.kept(D(2026, 12, 2), writes=900_000)
        whole = self.cost(D(2026, 11, 1), D(2026, 12, 29))
        self.assertEqual((whole["requests"], whole["traffic"], whole["writes"]), ("2.00", "0.20", 2_100_000))     # 200 000 x 5 a million + 1 000 000 x 1
        late = self.cost(D(2026, 11, 15), D(2026, 11, 30))              # the first days had used the free ones already
        self.assertEqual((late["requests"], late["traffic"], late["writes"]), ("1.00", "0.20", 600_000))
        self.assertEqual(self.cost(D(2026, 12, 1), D(2026, 12, 29))["requests"], "0.00")

    def test_after_a_move_the_new_hoster_costs(self):
        other = hosters.save_hoster("Other", "s3.example.org", self.operator)
        self.price(other, D(2026, 1, 1), per_gigabyte="0.06")
        self.kept(D(2026, 11, 1), 110)
        self.kept(D(2026, 11, 16), 110, other)
        found = economics.figures(D(2026, 11, 1), D(2026, 11, 30))
        self.assertEqual({row["name"]: row["storage"] for row in found["hosters"]}, {"Other": "3.30", "Cloudflare R2": "1.50"})
        self.assertEqual((found["cost"], found["used_bytes"]), ({"total": "4.80", "complete": True}, 110 * G))
        self.assertEqual([(row["name"], row["in_use"]) for row in found["hosters"]], [("Other", False), ("Cloudflare R2", True)])

    def test_on_the_day_of_a_move_both_cost_and_it_is_stored_once(self):
        other = hosters.save_hoster("Other", "s3.example.org", self.operator)
        self.price(other, D(2026, 1, 1), per_gigabyte="0.06")
        self.kept(D(2026, 11, 16), 110)
        self.kept(D(2026, 11, 16), 110, other)
        found = economics.figures(D(2026, 11, 16), D(2026, 11, 16))
        self.assertEqual((found["used_bytes"], found["course"][0]["used_bytes"]), (110 * G, 110 * G))
        self.assertEqual({row["name"]: row["storage"] for row in found["hosters"]}, {"Other": "0.22", "Cloudflare R2": "0.10"})

    def test_a_fixed_amount_a_month(self):
        backup = hosters.save_hoster("Backup", "", self.operator)
        self.price(backup, D(2026, 11, 16), monthly="9")
        self.assertEqual(self.cost(D(2026, 11, 1), D(2026, 11, 30), "Backup")["fixed"], "4.50")
        self.price(backup, D(2026, 12, 1), monthly="0")
        self.assertEqual(economics.figures(D(2026, 12, 1), D(2026, 12, 29))["cost"]["total"], "0.00")
        hosters.delete_hoster(backup, self.operator)                    # it never kept a file of ours

    def test_without_a_price_the_cost_is_not_known(self):
        self.r2.prices.all().delete()
        self.kept(D(2026, 11, 1), 110)
        found = economics.figures(D(2026, 11, 1), D(2026, 11, 30))
        self.assertEqual((found["cost"], found["hosters"][0]["priced"]), ({"total": "0.00", "complete": False}, False))

    def test_today_is_what_is_kept_this_moment(self):
        self.kept(D(2026, 12, 28), 1000)
        content = StoredContent.objects.create(user=self.carl, size=310 * G, state=StoredContent.KEPT, slot="a", link_until=timezone.now())
        StoredItem.objects.create(user=self.carl, name="a", slot="a", content=content)
        found = economics.figures(D(2026, 12, 28), D(2027, 1, 31))      # what is still to come is left out
        self.assertEqual((found["to"], found["used_bytes"], found["course"][0]["used_bytes"], found["now"]["used_bytes"]), ("2026-12-29", 310 * G, 1000 * G, 310 * G))
        self.assertEqual(found["now"]["monthly_cost"], "9.00")
        self.assertEqual(found["packages"], [{"name": "", "size": "5 GB", "gigabytes": 5.0, "paid": False, "accounts": 1, "used_bytes": 310 * G,
                                              "monthly_gross": "0.00", "monthly_net": "0.00", "monthly_cost": "9.30"}])

    def test_before_the_first_record_nothing_is_known(self):
        self.kept(D(2026, 12, 28), 110)
        found = economics.figures(D(2026, 12, 26), D(2026, 12, 29))
        self.assertEqual((found["recorded_since"], [day["used_bytes"] for day in found["course"]]), ("2026-12-28", [None, None, 110 * G, 0]))


class IncomeTests(BooksCase):
    def setUp(self):
        super().setUp()
        self.offer(100, "11.90", "119.00")
        self.offer(1000, "59.50")
        self.on_day(D(2026, 12, 29))

    def figures(self, begin=D(2026, 12, 1), end=D(2026, 12, 29)) -> dict:
        return economics.figures(begin, end)

    def test_what_came_in_and_what_went_back(self):
        services.set_setting("payment_percent", "2", self.operator)
        services.set_setting("payment_fixed", "0,30", self.operator)
        one = self.subscriber("ann", D(2026, 11, 5), months=2)          # 11.90 in November, 11.90 on December 5
        two = self.subscriber("ben", D(2026, 12, 10), pricing="yearly")
        Payment.objects.filter(order__in=[one, two]).update(vat_percent=19)
        Payment.objects.filter(order=one).update(vat_amount=Decimal("1.90"))
        Payment.objects.filter(order=two).update(vat_amount=Decimal("19.00"))
        with self.captureOnCommitCallbacks(execute=True):
            billing.refund(two, self.operator)
        self.moved(two.payments.get(kind=Payment.REFUND), D(2026, 12, 12), vat_amount=Decimal("19.00"))
        found = self.figures()
        self.assertEqual(found["income"], {"gross": "11.90", "vat": "1.90", "net": "10.00", "refunds": "119.00", "fees": "3.22", "payments": 2, "reversals": 1})
        self.assertEqual((found["result"], found["fees_known"]), ("6.78", True))
        self.assertEqual((found["before"]["from"], found["before"]["to"], found["before"]["income"]["net"]), ("2026-11-01", "2026-11-29", "10.00"))
        self.assertEqual({day["from"]: (day["net"], day["fees"]) for day in found["course"] if day["net"] != "0.00"},
                         {"2026-12-05": ("10.00", "0.54"), "2026-12-10": ("100.00", "2.68"), "2026-12-12": ("-100.00", "0.00")})

    def test_another_currency_stands_beside_it(self):
        self.moved(self.subscriber("ann", D(2026, 12, 5)).payments.get(), D(2026, 12, 5), currency="CHF")
        self.assertEqual((self.figures()["income"]["gross"], self.figures()["other_currencies"]), ("0.00", {"CHF": "11.90"}))

    def test_other_sales_of_the_store_are_not_in_it(self):
        order = self.subscriber("ann", D(2026, 12, 5))
        Order.objects.filter(pk=order.pk).update(app=self.live_app())
        self.assertEqual(self.figures()["income"]["gross"], "0.00")

    def live_app(self):
        publisher = Publisher.objects.create(slug="other", name="Other", state=Publisher.APPROVED)
        return App.objects.create(app_id="org.example.other", publisher=publisher, name="Other")

    def test_who_pays(self):
        self.subscriber("ann", D(2026, 11, 5), months=2)                # to January 3
        self.subscriber("ben", D(2026, 11, 10))                         # to December 9, and no longer
        self.subscriber("eve", D(2026, 12, 1), 100)
        self.subscriber("eve", D(2026, 12, 15), 1000)                   # more storage: the same account, not a new one
        found = self.figures()
        self.assertEqual(found["accounts"], {"paying": 2, "new": 1, "left": 1})
        self.assertEqual(found["before"]["accounts"], {"paying": 2, "new": 2, "left": 0})
        self.assertEqual([day["paying"] for day in found["course"]][:10], [3] * 9 + [2])
        now = found["now"]
        self.assertEqual((now["paying"], now["ending"], now["sold_bytes"], now["monthly_gross"]), (2, 0, 1100 * 1024 ** 3, "71.40"))
        self.assertEqual([(p["size"], p["accounts"], p["monthly_gross"]) for p in found["packages"]], [("5 GB", 0, "0.00"), ("100 GB", 1, "11.90"), ("1000 GB", 1, "59.50")])

    def test_who_was_away_is_new_again(self):
        self.subscriber("ann", D(2026, 10, 1))                          # to October 30
        self.subscriber("ann", D(2026, 12, 20))
        self.assertEqual(self.figures()["accounts"], {"paying": 1, "new": 1, "left": 0})
        self.assertEqual(self.figures(D(2026, 10, 1), D(2026, 10, 31))["accounts"], {"paying": 0, "new": 1, "left": 1})

    def test_a_year_paid_at_once_brings_a_twelfth_a_month(self):
        order = self.subscriber("ann", D(2026, 12, 5), pricing="yearly")
        Payment.objects.filter(order=order).update(vat_percent=19)
        self.assertEqual((self.figures()["now"]["monthly_gross"], self.figures()["now"]["monthly_net"]), ("9.92", "8.33"))
        with self.captureOnCommitCallbacks(execute=True):
            billing.cancel_subscription(order)
        now = self.figures()["now"]
        self.assertEqual((now["paying"], now["ending"], now["monthly_net"]), (1, 1, "0.00"))


class RangeTests(StorageCase):
    def test_what_a_range_is_held_against(self):
        for begin, end, expected in ((D(2026, 12, 1), D(2026, 12, 20), (D(2026, 11, 1), D(2026, 11, 20))), (D(2027, 2, 1), D(2027, 2, 28), (D(2027, 1, 1), D(2027, 1, 31))),
                                     (D(2026, 12, 1), D(2026, 12, 31), (D(2026, 11, 1), D(2026, 11, 30))), (D(2027, 3, 1), D(2027, 3, 30), (D(2027, 2, 1), D(2027, 2, 28))),
                                     (D(2026, 1, 1), D(2026, 12, 31), (D(2025, 1, 1), D(2025, 12, 31))), (D(2026, 12, 23), D(2026, 12, 29), (D(2026, 12, 16), D(2026, 12, 22)))):
            self.assertEqual(economics.before(begin, end), expected, begin)

    def test_the_steps_cover_the_range_once(self):
        begin, end = D(2026, 10, 14), D(2027, 1, 5)
        for step, number in (("day", 84), ("week", 13), ("month", 4)):
            cut = economics.steps(begin, end, step)
            self.assertEqual((len(cut), cut[0][0], cut[-1][1]), (number, begin, end), step)
            self.assertEqual([first for first, _ in cut[1:]], [last + economics.DAY for _, last in cut[:-1]])
        self.assertEqual([economics.step_of(begin, begin + dt.timedelta(days=n)) for n in (0, 44, 45, 199, 200)], ["day", "day", "week", "week", "month"])


class ServiceTests(BooksCase):
    ROOT = "/v1/storage/admin/"

    def ask(self, method: str, path: str, status: int = 200, role: str = "admin", **body) -> dict:
        user = User.objects.filter(email=role + "@team.example").first() or User.objects.create_user(role + "@team.example", PASSWORD, email_verified=True,
                                                                                                    is_staff=True, operator_roles=[role])
        token, _ = operators.sign_in(None, user.email, PASSWORD)
        call = getattr(self.client, method.lower())
        answer = call(self.ROOT + path, headers={"Authorization": "Bearer " + token}, **({"data": body, "content_type": "application/json"} if method != "GET" else {}))
        self.assertEqual(answer.status_code, status, answer.content)
        return answer.json()

    def test_it_is_the_staffs(self):
        for path in ("economics", "hosters"):
            self.assertEqual(self.client.get(self.ROOT + path).status_code, 401)
            self.assertEqual(self.client.get(self.ROOT + path, headers=self.token(self.carl)).status_code, 401)      # an account's own token is none of the team's
            self.ask("GET", path, role="auditor")
        for method, path in (("POST", "hosters"), ("PUT", f"hosters/{self.r2.pk}"), ("DELETE", f"hosters/{self.r2.pk}"), ("POST", f"hosters/{self.r2.pk}/prices"),
                             ("DELETE", f"hosters/{self.r2.pk}/prices/{self.r2.prices.get().pk}"), ("PUT", "payments"), ("DELETE", "hosters/99")):
            for role in ("auditor", "support", "reviewer"):
                self.assertEqual(self.ask(method, path, 403, role)["error"], "forbidden")
        self.assertEqual(self.r2.prices.count(), 1)

    def test_the_figures(self):
        found = self.ask("GET", "economics")                            # this month up to today
        today = timezone.localdate()
        self.assertEqual((found["from"], found["to"], found["currency"], found["connected"]), (today.replace(day=1).isoformat(), today.isoformat(), "EUR", True))
        found = self.ask("GET", "economics?from=2026-01-01&to=2026-12-01&step=month")
        self.assertEqual((found["step"], len(found["course"])), ("month", 12))
        for wrong in ("from=yesterday", "from=2026-12-01&to=2026-11-01", "from=2001-01-01", "step=hour", "from=2026-12-01&to=", "from=2024-01-01&step=day"):
            self.ask("GET", "economics?" + wrong, 200 if wrong.endswith("to=") else 400)

    def test_without_a_storage_there_are_figures_too(self):
        with override_settings(STORAGE_SECRET_ACCESS_KEY=""):
            found = self.ask("GET", "economics")
            self.assertEqual((found["connected"], found["recorded_since"], found["hosters"], found["now"]["monthly_cost"]), (False, None, [], "0.00"))

    def test_the_hosters_are_kept_there(self):
        self.assertEqual(self.ask("GET", "hosters")["hosters"][0]["prices"][0]["per_gigabyte"], "0.03")
        made = self.ask("POST", "hosters", 201, name="Backup")
        self.assertEqual((made["name"], made["in_use"], made["prices"]), ("Backup", False, []))
        path = f"hosters/{made['id']}"
        self.assertEqual(self.ask("PUT", path, address="S3.Example.org.")["address"], "s3.example.org")
        priced = self.ask("POST", path + "/prices", valid_from="2027-01-01", currency="usd", rate="1.0704", per_gigabyte=0.0185, free_writes=1000000, monthly="4.5")
        self.assertEqual({name: priced["prices"][0][name] for name in ("valid_from", "currency", "rate", "gigabyte", "per_gigabyte", "free_writes", "monthly", "per_gigabyte_out")},
                         {"valid_from": "2027-01-01", "currency": "USD", "rate": "1.0704", "gigabyte": G, "per_gigabyte": "0.0185", "free_writes": "1000000", "monthly": "4.5",
                          "per_gigabyte_out": "0"})
        for wrong in ({"valid_from": "soon", "currency": "USD"}, {"valid_from": "2027-01-01"}, {"valid_from": "2027-01-01", "currency": "USD", "rate": [1]},
                      {"valid_from": "2027-01-01", "currency": "USD", "gigabyte": "1000"}, {"valid_from": "2027-01-01", "currency": "USD", "monthly": "much"}):
            self.ask("POST", path + "/prices", 400, **wrong)
        self.assertEqual(self.ask("DELETE", f"{path}/prices/{priced['prices'][0]['id']}")["prices"], [])
        self.ask("DELETE", f"{path}/prices/{priced['prices'][0]['id']}", 404)
        self.ask("DELETE", path)
        self.ask("DELETE", path, 404)
        self.assertEqual(self.ask("PUT", "payments", percent="2,9", fixed="0.35"), {"percent": "2.9", "fixed": "0.35"})
        self.assertEqual(self.ask("PUT", "payments", percent=""), {"percent": "0", "fixed": "0.35"})
        self.ask("PUT", "payments", 400, percent="101")

    def test_more_accounts_are_no_more_questions(self):
        self.offer(100, "11.90")

        def questions() -> int:
            with CaptureQueriesContext(connection) as asked:
                economics.figures(D(2026, 1, 1), D(2026, 12, 29))
            return len(asked)

        self.subscriber("ann", D(2026, 11, 5))
        few = questions()
        for name in ("ben", "eve", "dan"):
            self.subscriber(name, D(2026, 11, 5))
        self.assertEqual(questions(), few)
