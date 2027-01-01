"""The offers of the cloud storage in the operator's hands: the days they are
sold on, a new price prepared before its day, what a change leaves alone, and
the service UltraCloud Admin changes them with."""

from __future__ import annotations

import datetime as dt
import importlib

from django.apps import apps
from django.test import override_settings

from ultrastore_portal.accounts import operators
from ultrastore_portal.storage import economics, services
from ultrastore_portal.storage.models import StoragePlan, StoragePurchase
from ultrastore_portal.store.models import AuditEntry

from .test_portal import PASSWORD, User
from .test_storage import StorageCase

D = dt.date


class PlanCase(StorageCase):
    def plan(self, monthly="2.49", gigabytes=100, title="Basic", yearly="", active=True, starts="", ends="", plan=None) -> StoragePlan:
        return services.save_plan(str(gigabytes), title, monthly, yearly, active, self.operator, starts=starts, ends=ends, plan=plan)

    def sold(self) -> list[str]:
        return [f"{plan.title} {plan.monthly}" for plan in services.offers()]


class DaysTests(PlanCase):
    def test_an_offer_is_sold_from_its_first_day_to_its_last(self):
        plan = self.plan(starts="2027-02-01", ends="2027-02-28")
        self.sign_in("carl@example.org")
        for day, state, page in ((D(2027, 1, 31), "coming", 404), (D(2027, 2, 1), "on_sale", 200), (D(2027, 2, 28), "on_sale", 200), (D(2027, 3, 1), "over", 404)):
            self.on_day(day)
            self.assertEqual((plan.state, self.sold(), self.client.get("/storage/100/monthly/").status_code), (state, ["Basic 2.49"] if page == 200 else [], page), day)
            if page == 404:
                with self.assertRaisesMessage(services.Refused, "not offered"):
                    services.buy(self.carl, plan, "monthly")
        self.on_day(D(2027, 2, 2))
        self.assertContains(self.client.get("/storage/"), "can be bought until 28 February 2027")

    def test_a_new_price_is_prepared_before_its_day(self):
        now = self.plan()
        with self.assertRaisesMessage(services.Refused, "Basic, 100 GB is offered without an end"):
            self.plan("2.99", starts="2027-02-01")
        self.plan(ends="2027-01-31", plan=now)
        with self.assertRaisesMessage(services.Refused, "is offered up to 2027-01-31"):
            self.plan("2.99", starts="2027-01-31")
        self.plan("2.99", starts="2027-02-01")
        self.sign_in("carl@example.org")
        for day, price in ((D(2027, 1, 31), "2.49"), (D(2027, 2, 1), "2.99")):      # one address for the size, each day's price behind it
            self.on_day(day)
            self.assertEqual(self.sold(), ["Basic " + price])
            self.assertContains(self.client.get("/storage/100/monthly/"), price + " EUR now and every month")
        self.plan("1.49", active=False)                                         # one that is not offered is in nobody's way

    def test_the_days_are_days(self):
        for days in ({"starts": "1.2.2027"}, {"ends": "2027-02-30"}, {"starts": "soon"}):
            with self.assertRaisesMessage(services.Refused, "as YYYY-MM-DD"):
                self.plan(**days)
        with self.assertRaisesMessage(services.Refused, "before the first"):
            self.plan(starts="2027-02-02", ends="2027-02-01")
        self.assertFalse(StoragePlan.objects.exists())

    def test_the_operator_s_page_has_them(self):
        self.sign_in("operator@example.org")
        self.post("/operator/storage/", {"action": "plan", "gigabytes": "100", "title": "Basic", "monthly": "2.49", "active": "on", "ends": "2099-01-31"})
        self.post("/operator/storage/", {"action": "plan", "gigabytes": "100", "title": "Basic", "monthly": "2.99", "active": "on", "starts": "2099-02-01"})
        self.assertEqual([(str(plan.monthly), plan.starts, plan.ends) for plan in StoragePlan.objects.all()], [("2.49", None, D(2099, 1, 31)), ("2.99", D(2099, 2, 1), None)])
        page = self.client.get("/operator/storage/")
        self.assertContains(page, 'value="2099-01-31"')
        self.assertContains(page, "not yet")


class BoughtTests(PlanCase):
    def test_what_was_bought_stays_as_it_was(self):
        plan = self.plan()
        order = self.bought()
        self.assertEqual(order.storage.plan, plan)
        self.plan("9.99", 200, "Large", ends="2020-01-31", plan=plan)           # everything of it is changed, and it is over
        order.refresh_from_db()
        self.assertEqual((order.storage.name, str(order.list_price), self.mine()["limit_bytes"], self.mine()["paid"][0]["renews"]),
                         ("Basic, 100 GB", "2.49", 100 * 1024 ** 3, True))

    def test_only_an_offer_nobody_bought_is_deleted(self):
        plan, other = self.plan(), self.plan(gigabytes=200)
        self.bought()
        services.delete_plan(other, self.operator)
        with self.assertRaisesMessage(services.Refused, "stays in the books"):
            services.delete_plan(plan, self.operator)
        self.assertEqual(list(StoragePlan.objects.all()), [plan])
        self.assertEqual(AuditEntry.objects.filter(action="storage.plan.delete").count(), 1)

    def test_the_purchases_from_before_know_their_offer(self):
        plan = self.plan()
        self.bought()
        StoragePurchase.objects.update(plan=None)
        importlib.import_module("ultrastore_portal.storage.migrations.0010_bought_plans").link(apps, None)
        self.assertEqual(StoragePurchase.objects.get().plan, plan)

    def test_two_offers_of_a_size_are_two_packages(self):
        plan = self.plan()
        self.bought()
        self.plan("2.99", title="Start", plan=plan)
        dora = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.bought(user=dora)
        today = services.timezone.localdate()
        self.assertEqual([(row["name"], row["accounts"], row["monthly_gross"]) for row in economics.figures(today, today)["packages"] if row["paid"]],
                         [("Basic", 1, "2.49"), ("Start", 1, "2.99")])


class ServiceTests(PlanCase):
    ROOT = "/v1/storage/admin/"

    def ask(self, method: str, path: str, status: int = 200, role: str = "admin", **body) -> dict:
        user = User.objects.filter(email=role + "@team.example").first() or User.objects.create_user(role + "@team.example", PASSWORD, email_verified=True,
                                                                                                    is_staff=True, operator_roles=[role])
        token, _ = operators.sign_in(None, user.email, PASSWORD)
        answer = getattr(self.client, method.lower())(self.ROOT + path, headers={"Authorization": "Bearer " + token},
                                                      **({"data": body, "content_type": "application/json"} if method != "GET" else {}))
        self.assertEqual(answer.status_code, status, answer.content)
        return answer.json()

    def test_who_manages_the_money_changes_them(self):
        plan = self.plan()
        self.assertEqual(self.client.get(self.ROOT + "plans").status_code, 401)
        for role in ("support", "reviewer", "moderator", "verifier"):
            self.assertEqual(self.ask("GET", "plans", 403, role)["error"], "forbidden")
        for role in ("auditor", "analyst"):
            self.assertEqual(len(self.ask("GET", "plans", role=role)["plans"]), 1)
            for method, path in (("POST", "plans"), ("PUT", f"plans/{plan.pk}"), ("DELETE", f"plans/{plan.pk}"), ("PUT", "settings")):
                self.assertEqual(self.ask(method, path, 403, role)["error"], "forbidden")

    def test_an_offer_from_its_first_day_to_its_deletion(self):
        made = self.ask("POST", "plans", 201, gigabytes=100, title="Basic", monthly="2,49", starts="2099-02-01")
        self.assertEqual({name: value for name, value in made.items() if name != "id"},
                         {"gigabytes": 100, "title": "Basic", "name": "Basic, 100 GB", "size": "100 GB", "active": True, "state": "coming", "monthly": "2.49", "yearly": None,
                          "starts": "2099-02-01", "ends": None, "subscribers": 0, "bought": False})
        path = f"plans/{made['id']}"
        changed = self.ask("PUT", path, gigabytes=200, yearly=24.9, starts=None)    # what is left out stays
        self.assertEqual([changed[name] for name in ("size", "title", "monthly", "yearly", "starts", "state")], ["200 GB", "Basic", "2.49", "24.90", None, "on_sale"])
        self.assertEqual(self.ask("PUT", path, monthly="", ends="2020-12-31")["state"], "over")
        self.assertEqual(self.ask("PUT", path, active=False)["state"], "off")
        self.ask("DELETE", path)
        self.ask("DELETE", path, 404)
        self.ask("PUT", path, 404)
        self.assertEqual(AuditEntry.objects.filter(target_kind="storage", action="storage.plan").count(), 4)

    def test_one_that_was_bought(self):
        plan = self.plan()
        order = self.bought()
        card = self.ask("GET", "plans")["plans"][0]
        self.assertEqual((card["subscribers"], card["bought"]), (1, True))
        self.assertIn("stays in the books", self.ask("DELETE", f"plans/{plan.pk}", 400)["error_description"])
        services.end_renewals(type(order).objects.filter(pk=order.pk), "a test", by=type(order).BY_REPLACED)
        order.refresh_from_db()
        self.assertEqual((order.cancelled_by, order.cancelled_at is not None), ("replaced", True))
        card = self.ask("GET", "plans")["plans"][0]
        self.assertEqual((card["subscribers"], card["bought"]), (0, True))

    def test_they_come_by_size_and_day(self):
        large, first = self.plan(gigabytes=200), self.plan(ends="2099-01-31")
        later = self.plan("2.99", starts="2099-02-01")
        self.assertEqual([card["id"] for card in self.ask("GET", "plans")["plans"]], [first.pk, later.pk, large.pk])

    def test_what_is_no_offer_is_refused(self):
        self.plan()
        good = {"gigabytes": 300, "monthly": "5"}
        for wrong in ({"gigabytes": None}, {"gigabytes": 1.5}, {"gigabytes": 100}, {"gigabytes": True}, {"gigabytes": [1]}, {"monthly": None}, {"monthly": "0"}, {"monthly": {}},
                      {"title": "x" * 41}, {"title": 5}, {"starts": "soon"}, {"ends": 20270101}, {"active": "yes"}, {"starts": "2027-02-02", "ends": "2027-02-01"}):
            self.ask("POST", "plans", 400, **{**good, **wrong})
        self.assertEqual(StoragePlan.objects.count(), 1)

    def test_what_holds_for_everybody(self):
        self.plan()
        found = self.ask("GET", "plans")
        self.assertEqual([found[name] for name in ("free_gb", "currency", "chatcube_paid_mb", "chatcube_free_mb", "selling")], ["5", "EUR", "2048", "0", True])
        self.assertEqual(self.ask("PUT", "settings", free_gb="100", chatcube_free_mb="128"),
                         {"free_gb": "100", "currency": "EUR", "chatcube_paid_mb": "2048", "chatcube_free_mb": "128"})
        self.assertEqual(self.ask("GET", "plans")["plans"][0]["state"], "too_small")        # everybody has as much
        self.ask("PUT", "settings", 400, free_gb="10", currency="euro")                     # all of it, or nothing
        self.assertEqual(services.setting("free_gb"), "100")
        with override_settings(STORAGE_SECRET_ACCESS_KEY=""):
            self.assertFalse(self.ask("GET", "plans")["selling"])
