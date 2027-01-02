"""The paid plans of our services: what the operator sets, what is offered
and where, buying one and another in its place, what it has to do with the
cloud storage (nothing), and an account that leaves."""

from __future__ import annotations

import datetime as dt
import runpy
from decimal import Decimal
from unittest import mock

from django.core import mail
from django.core.exceptions import ImproperlyConfigured
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal import settings as portal_settings
from ultrastore_portal.accounts import closure
from ultrastore_portal.affiliates.models import AffiliateProfile, Attribution, Binding
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payment
from ultrastore_portal.billing.providers import Report
from ultrastore_portal.plans import registry, services
from ultrastore_portal.plans.models import Plan, PlanPurchase
from ultrastore_portal.store import constants
from ultrastore_portal.store.models import App, AuditEntry

from .test_portal import PASSWORD, ROOT, User
from .test_storage import GB, StorageCase

AI = {"ai.allowance": "4500", "ai.capabilities": ["chat", "translate"], "ai.models": ["standard"]}
MEETINGS = {"chatcube.meeting_people": "100", "chatcube.meeting_minutes": "1440"}
BOTH = ["ai", "chatcube"]


class PlansCase(StorageCase):
    sold = BOTH

    def setUp(self):
        super().setUp()
        override = override_settings(PLANS=self.sold)
        override.enable()
        self.addCleanup(override.disable)

    def plan(self, code="cloud", name="UltraAI Cloud", monthly="7.99", yearly="79.90", active=True, product="ai", grants=None, **more) -> Plan:
        """The plan under this code, made or changed."""
        return services.save_plan(self.operator, product=product, code=code, name=name, monthly=monthly, yearly=yearly, active=active, plan=Plan.objects.filter(product=product, code=code).first(),
                                  grants=grants or {"ai": AI, "chatcube": MEETINGS}[product], **more)

    def paid(self, plan: Plan, pricing="monthly", user=None) -> Order:
        return self.pay(services.buy(user or self.carl, plan, pricing))

    def has(self, user=None) -> list[tuple]:
        return [(p.name, p.order.cycle, p.renews) for p in services.purchases(user or self.carl) if p.lasts]

    def listed(self) -> list[dict]:
        return self.client.get("/v1/plans").json()["plans"]


class RegistryTests(PlansCase):
    def test_what_a_plan_allows_is_checked_and_complete(self):
        self.assertEqual(registry.clean("ai", {**AI, "ai.capabilities": ["translate", "chat", "chat"]}),
                         {"ai.cloud": True, "ai.allowance": 4500, "ai.capabilities": ["chat", "translate"], "ai.models": ["standard"]})
        self.assertEqual(registry.clean("ai", registry.clean("ai", AI)), registry.clean("ai", AI))   # as it is kept, it can be saved again
        for wrong in ({"ai.allowance": "0"}, {"ai.allowance": "4.5"}, {"ai.allowance": ""}, {"ai.allowance": True}, {"ai.allowance": "٣"}, {"ai.allowance": "9" * 13},
                      {"ai.models": []}, {"ai.models": ["huge"]}, {"ai.models": "standard"}, {"storage.bytes": 5}):
            with self.assertRaises(registry.Wrong, msg=wrong):
                registry.clean("ai", {**AI, **wrong})

    def test_every_product_can_be_read(self):
        for key, product in registry.PRODUCTS.items():
            self.assertRegex(key, "^[a-z]{1,20}$")
            for name, entitlement in product.entitlements.items():
                self.assertTrue(name.startswith(key + "."), name)
                self.assertIn(entitlement.kind, (registry.ALWAYS, registry.NUMBER, registry.CHOICES))
                self.assertEqual(bool(entitlement.choices), entitlement.kind == registry.CHOICES)
        self.assertEqual(registry.lines("ai", registry.clean("ai", AI)), ["Chat, Translation", "Models: Standard"])


class OfferTests(PlansCase):
    def test_nothing_is_there_until_the_operator_offers_it(self):
        self.assertEqual((list(Plan.objects.all()), self.listed()), ([], []))
        self.assertContains(self.client.get("/plans/"), "nothing to subscribe to")
        self.sign_in("carl@example.org")
        self.assertNotContains(self.client.get("/account/"), "Paid plans")

    def test_a_product_is_sold_once_the_server_says_so(self):
        plan = self.plan()
        self.plan("enterprise", "ChatCube Enterprise", product="chatcube")
        self.sign_in("carl@example.org")
        for sold, seen in (([], []), (["chatcube"], ["ChatCube Enterprise"]), (BOTH, ["UltraAI Cloud", "ChatCube Enterprise"])):
            with override_settings(PLANS=sold):
                self.assertEqual([row["name"] for row in self.listed()], seen)
                self.assertEqual(self.client.get("/plans/ai/cloud/monthly/").status_code, 200 if "ai" in sold else 404)
                if "ai" not in sold:
                    with self.assertRaisesMessage(services.Refused, "not offered"):
                        services.buy(self.carl, plan, "monthly")
        with override_settings(PAYMENT_PROVIDER=""):
            self.assertEqual(self.listed(), [])

    def test_the_setting_names_products_there_are(self):
        def sold(plans: str) -> list[str]:
            with mock.patch.dict("os.environ", {"ULTRASTORE_PORTAL_PLANS": plans}):
                return runpy.run_path(portal_settings.__file__)["PLANS"]
        self.assertEqual((sold(" ai, chatcube "), sold("")), (["ai", "chatcube"], []))
        with self.assertRaisesMessage(ImproperlyConfigured, "names no product of ours: storage"):   # the storage is sold by having one
            sold("ai,storage")

    def test_the_list_for_applications(self):
        self.offer(100, "2.49", "")
        self.plan(summary="On our servers")
        answer = self.client.get("/v1/plans")
        self.assertEqual(answer["Access-Control-Allow-Origin"], "*")
        self.assertEqual(answer.json(), {"currency": "EUR", "url": ROOT + "/plans/", "plans": [
            {"product": "storage", "plan": "100gb", "name": "100 GB", "summary": "", "monthly": "2.49", "per_seat": False, "vat_included": True,
             "grants": {"storage.bytes": 100 * GB, "chatcube.file_bytes": 2 * GB}, "buy": {"monthly": ROOT + "/storage/100/monthly/"}},
            # What the account may use up is between the operator and the service.
            {"product": "ai", "plan": "cloud", "name": "UltraAI Cloud", "summary": "On our servers", "monthly": "7.99", "yearly": "79.90", "per_seat": False, "vat_included": True,
             "grants": {"ai.cloud": True, "ai.capabilities": ["chat", "translate"], "ai.models": ["standard"]},
             "buy": {"monthly": ROOT + "/plans/ai/cloud/monthly/", "yearly": ROOT + "/plans/ai/cloud/yearly/"}}]})
        self.sign_in("carl@example.org")
        for row in answer.json()["plans"]:
            for address in row["buy"].values():
                self.assertEqual(self.client.get(address.removeprefix(ROOT)).status_code, 200, address)

    def test_the_page_lists_them_in_their_order_beside_the_storage(self):
        self.offer(100)
        self.offer(1024, "7.99")
        self.plan("pro", "UltraAI Cloud Pro", "19.99", "", rank="2")
        self.plan(rank="1")
        self.plan("old", "UltraAI Cloud Old", active=False)
        page = self.client.get("/plans/")
        self.assertContains(page, "100 GB to 1 TB")
        self.assertContains(page, "Models: Standard")
        self.assertNotContains(page, "4500")
        self.assertNotContains(page, "UltraAI Cloud Old")
        self.assertNotContains(page, "/plans/ai/pro/yearly/")
        text = page.content.decode()
        self.assertLess(text.index("/plans/ai/cloud/monthly/"), text.index("/plans/ai/pro/monthly/"))


class OperatorTests(PlansCase):
    FORM = {"action": "plan", "product": "ai", "code": "cloud", "name": "UltraAI Cloud", "monthly": "7,99", "active": "on",
            "grant:ai.allowance": "4500", "grant:ai.capabilities": ["chat", "vision"], "grant:ai.models": ["standard"]}

    def test_set_on_the_page(self):
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/plans/"), "People in a meeting")
        self.assertContains(self.client.get("/operator/"), "/operator/plans/")
        self.post("/operator/plans/", self.FORM)
        plan = Plan.objects.get()
        self.assertEqual((plan.code, plan.name, plan.monthly, plan.yearly, plan.active, plan.grants),
                         ("cloud", "UltraAI Cloud", Decimal("7.99"), None, True, {"ai.cloud": True, "ai.allowance": 4500, "ai.capabilities": ["chat", "vision"], "ai.models": ["standard"]}))
        # Changed: everything but its product and its code.
        self.post("/operator/plans/", {**self.FORM, "plan": plan.pk, "product": "chatcube", "code": "other", "name": "UltraAI  Cloud Plus", "yearly": "79.90", "active": ""})
        plan.refresh_from_db()
        self.assertEqual((plan.product, plan.code, plan.name, plan.yearly, plan.active), ("ai", "cloud", "UltraAI Cloud Plus", Decimal("79.90"), False))
        self.assertEqual(AuditEntry.objects.filter(action="plans.plan", target="ai/cloud").count(), 2)
        self.post("/operator/plans/", {"action": "delete", "plan": plan.pk})
        self.assertFalse(Plan.objects.exists())

    def test_one_that_is_refused_comes_back_as_it_was_typed(self):
        self.sign_in("operator@example.org")
        page = self.client.post("/operator/plans/", {**self.FORM, "monthly": "cheap", "summary": "Typed once"})
        self.assertContains(page, "A price is an amount of money")
        self.assertContains(page, 'value="Typed once"', count=1)
        self.assertContains(page, 'value="vision" checked')
        self.assertFalse(Plan.objects.exists())
        plan = self.plan()
        page = self.client.post("/operator/plans/", {**self.FORM, "plan": plan.pk, "name": "Typed twice", "grant:ai.models": []})
        self.assertContains(page, "Models: choose at least one of Standard, Large.")
        self.assertContains(page, 'value="Typed twice"', count=1)
        plan.refresh_from_db()
        self.assertEqual(plan.name, "UltraAI Cloud")
        for given in ({"action": "plan", "product": "nothing"}, {"action": "delete"}, {}):
            self.assertContains(self.client.post("/operator/plans/", given, follow=True), "Nothing was chosen")
        self.assertEqual(self.client.post("/operator/plans/", {"action": "delete", "plan": "999"}).status_code, 404)

    def test_what_makes_no_plan(self):
        for wrong, because in (({"code": "Cloud"}, "small letters"), ({"code": "a--b"}, "small letters"), ({"code": "a" * 41}, "small letters"), ({"name": " "}, "needs a name"),
                               ({"name": "x" * 61}, "at most 60"), ({"summary": "x" * 201}, "at most 200"), ({"monthly": "", "yearly": ""}, "needs a price"), ({"rank": "-1"}, "whole number from 0")):
            with self.assertRaisesMessage(services.Refused, because):
                self.plan(**wrong)
        with self.assertRaisesMessage(services.Refused, "no such product"):
            services.save_plan(self.operator, product="storage", code="x", name="X", grants={})
        self.plan()
        with self.assertRaisesMessage(services.Refused, "the code cloud already"):
            services.save_plan(self.operator, product="ai", code="cloud", name="Another", monthly="1", grants=AI)
        self.plan("cloud", "ChatCube Enterprise", product="chatcube")                        # another product's may be called the same
        self.assertEqual(Plan.objects.count(), 2)

    def test_only_who_manages_the_money_changes_them(self):
        plan = self.plan()
        User.objects.create_user("auditor@example.org", PASSWORD, email_verified=True, is_staff=True, operator_role="auditor")
        self.assertEqual(self.client.get("/operator/plans/").status_code, 302)
        self.sign_in("carl@example.org")
        self.assertEqual(self.client.get("/operator/plans/").status_code, 403)
        self.sign_in("auditor@example.org")
        page = self.client.get("/operator/plans/")
        self.assertContains(page, "data-read-only")
        self.assertNotContains(page, "Add a plan")
        self.post("/operator/plans/", {"action": "delete", "plan": plan.pk})
        self.assertTrue(Plan.objects.exists())

    def test_one_that_was_bought_stays_in_the_books(self):
        plan = self.plan()
        self.paid(plan)
        with self.assertRaisesMessage(services.Refused, "stays in the books"):
            services.delete_plan(plan, self.operator)
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/plans/")
        self.assertContains(page, "1 subscription<")
        self.assertNotContains(page, "Delete it")


class BuyingTests(PlansCase):
    def test_bought_from_the_page(self):
        plan = self.plan()
        self.assertIn("signin", self.client.get("/plans/ai/cloud/monthly/")["Location"])      # an account it is for
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/account/"), "Paid plans</a>: none")
        self.assertContains(self.client.get("/plans/ai/cloud/monthly/"), "7.99 EUR now and every month")
        going = self.client.post("/plans/ai/cloud/monthly/")
        order = Order.objects.get()
        self.assertRedirects(going, f"/pay/{order.public_id}/", fetch_redirect_response=False)
        self.assertEqual((order.buyer, order.app_name, order.amount, order.cycle, order.plan.plan, order.plan.grants),
                         (self.carl, "UltraAI Cloud", Decimal("7.99"), "month", plan, plan.grants))
        self.assertEqual(self.has(), [])                                                      # not before it is paid
        self.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        self.assertEqual(self.has(), [("UltraAI Cloud", "month", True)])
        # The order's page, the mail and the plans page speak of a plan, not of an app to install.
        page = self.client.get(f"/pay/{order.public_id}/return/", follow=True)
        self.assertContains(page, "was bought for has UltraAI Cloud.")
        self.assertContains(page, "<li>Chat, Translation</li>")
        self.assertNotContains(page, "Install it")
        self.assertNotContains(page, "licence.ulic")
        self.assertIn("your account has the plan already", mail.outbox[-1].body)
        self.assertNotIn("licence", mail.outbox[-1].body)
        page = self.client.get("/plans/")
        self.assertContains(page, "What you pay for")
        self.assertContains(page, "Yours", count=1)                                           # what is paid for is not offered again
        self.assertNotContains(page, "/plans/ai/cloud/monthly/")
        self.assertContains(page, "/plans/ai/cloud/yearly/")
        self.assertContains(self.client.get("/account/"), "Paid plans</a>: UltraAI Cloud")
        self.assertContains(self.client.get(f"/pay/{order.public_id}/"), "Your account has the plan")
        self.assertContains(self.client.get(f"/v1/orders/{order.public_id}/receipt?secret={order.secret}"), "UltraAI Cloud")
        self.assertEqual(self.has(self.operator), [])                                         # it is Carl's alone

    def test_what_was_bought_stays_as_it_was_bought(self):
        order = self.paid(self.plan(), "yearly")
        changed = self.plan(name="UltraAI Cloud Small", yearly="99.90", active=False, grants={**AI, "ai.allowance": "1"})
        billing.apply(billing.test_report(order, Report.RENEWED))
        order.refresh_from_db()
        year = billing.add_cycle(timezone.localdate(), "year")
        self.assertEqual((order.payments.last().amount, order.paid_until, self.has(), order.plan.grants["ai.allowance"]),
                         (Decimal("79.90"), billing.add_cycle(year, "year"), [("UltraAI Cloud", "year", True)], 4500))
        self.assertEqual(changed.grants["ai.allowance"], 1)
        with override_settings(PLANS=[]):                                                     # the product is not sold any more; who has it cancels it here
            self.sign_in("carl@example.org")
            self.assertContains(self.client.get("/plans/"), "79.90 EUR every year")
            self.assertContains(self.client.get("/account/"), "Paid plans</a>: UltraAI Cloud")
        self.client.post(f"/orders/{order.public_id}/unsubscribe/?secret={order.secret}")
        self.assertEqual(self.has(), [("UltraAI Cloud", "year", False)])
        order.refresh_from_db()
        self.on_day(order.valid_until)
        self.assertEqual(len(services.purchases(self.carl)), 1)
        self.on_day(order.valid_until + dt.timedelta(days=1))
        self.assertEqual(services.purchases(self.carl), [])

    def test_another_plan_replaces_the_one_of_the_same_product_alone(self):
        self.offer(100)
        cloud, pro, enterprise = self.plan(), self.plan("pro", "UltraAI Cloud Pro", "19.99"), self.plan("enterprise", "ChatCube Enterprise", product="chatcube")
        stored, first, meetings = self.bought(100), self.paid(cloud), self.paid(enterprise)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/plans/ai/pro/monthly/"), "UltraAI Cloud, which you pay for now, is not renewed any more")
        second = self.paid(pro)
        self.bought(100, "yearly")                                                            # and the storage's own ends the storage's alone
        for order in (stored, first, meetings, second):
            order.refresh_from_db()
        self.assertEqual([order.subscription_status for order in (stored, first, meetings, second)], ["cancelled", "cancelled", "active", "active"])
        self.assertIn(f"replaced by order {second.public_id}", first.notes)
        self.assertEqual(self.has(), [("UltraAI Cloud Pro", "month", True), ("UltraAI Cloud", "month", False), ("ChatCube Enterprise", "month", True)])

    def test_the_same_again_is_refused_and_the_other_cycle_is_not(self):
        plan = self.plan()
        self.paid(plan)
        with self.assertRaisesMessage(services.Refused, "renewed every month"):
            services.buy(self.carl, plan, "monthly")
        self.paid(plan, "yearly")
        self.assertEqual(self.has(), [("UltraAI Cloud", "year", True), ("UltraAI Cloud", "month", False)])

    def test_what_cannot_be_bought(self):
        plan, off = self.plan(yearly=""), self.plan("off", "Switched off", active=False)
        self.sign_in("carl@example.org")
        for path in ("ai/cloud/yearly/", "ai/cloud/weekly/", "ai/off/monthly/", "ai/none/monthly/", "chatcube/cloud/monthly/", "storage/100gb/monthly/"):
            self.assertEqual(self.client.get("/plans/" + path).status_code, 404, path)
        for wanted, pricing in ((plan, "yearly"), (plan, "weekly"), (off, "monthly")):
            with self.assertRaisesMessage(services.Refused, "not offered"):
                services.buy(self.carl, wanted, pricing)
        self.assertFalse(Order.objects.exists())

    def test_a_refund_and_a_chargeback_take_it_back(self):
        plan = self.plan()
        billing.refund(self.paid(plan), self.operator)
        self.assertEqual(self.has(), [])
        order = self.paid(plan)
        self.pay(order, kind=Report.CHARGEBACK, payment=order.provider_transaction)
        self.assertEqual((order.status, self.has()), (Order.CHARGEBACK, []))

    def test_chatcube_s_paid_account_is_the_storage_and_no_other_plan(self):
        def passed() -> int:
            return self.client.post("/v1/chatcube/plan-pass", {"chatcube_id": "0" * 32}, content_type="application/json", headers=self.token(self.carl)).status_code
        self.paid(self.plan())
        self.assertEqual((passed(), self.mine()["chatcube"], self.mine()["limit_bytes"]), (402, {"file_bytes": 0}, 5 * GB))
        self.offer(100)
        self.bought(100)
        self.assertEqual((passed(), self.mine()["chatcube"]), (200, {"file_bytes": 2 * GB}))


class MoneyTests(PlansCase):
    def test_the_net_is_the_stores_and_no_affiliate_earns_on_it(self):
        with override_settings(AFFILIATES=True):
            anna = User.objects.create_user("anna@example.org", PASSWORD, email_verified=True)
            profile = AffiliateProfile.objects.create(user=anna, handle="anna", state=AffiliateProfile.ACTIVE)
            Binding.objects.create(customer=self.carl, affiliate=profile)
            self.paid(self.plan())
        payment = Payment.objects.get()
        self.assertEqual((payment.store_fee, payment.publisher_share, payment.fee_percent), (Decimal("7.99"), 0, 100))
        self.assertFalse(Attribution.objects.exists())

    def test_its_row_is_in_no_list_and_no_other_checkout(self):
        self.paid(self.plan())
        row = App.objects.get(kind=constants.PLAN)
        self.assertEqual((row.app_id, row.publisher.members.count(), services.listing(), row.get_absolute_url()), (services.LISTING_ID, 0, row, "/plans/"))
        self.assertFalse(App.objects.public().filter(pk=row.pk).exists())
        for path in (f"/v1/apps/{row.app_id}", f"/v1/products/{row.app_id}", f"/apps/{row.app_id}/", f"/market/p/{row.app_id}/"):
            self.assertEqual(self.client.get(path).status_code, 404, path)
        self.assertEqual(self.client.post("/v1/checkout", {"app": row.app_id}, content_type="application/json").status_code, 404)
        self.sign_in("operator@example.org")
        self.assertNotContains(self.client.get("/operator/apps/"), row.app_id)
        self.assertContains(self.client.get("/operator/orders/"), "UltraAI Cloud")
        self.assertContains(self.client.get(f"/operator/orders/{Order.objects.get().pk}/"), "UltraAI Cloud")


class LeavingTests(PlansCase):
    def test_an_account_leaves_once_nothing_is_renewed(self):
        plan = self.plan()
        order = self.paid(plan)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/account/leave/"), "pays for a plan")
        self.client.post(f"/orders/{order.public_id}/unsubscribe/?secret={order.secret}")
        self.assertNotContains(self.client.get("/account/leave/"), "pays for a plan")
        closure.request_deletion(self.carl)
        with self.assertRaisesMessage(services.Refused, "being deleted"):
            services.buy(self.carl, plan, "monthly")

    def test_an_erased_account_pays_for_nothing(self):
        order = self.paid(self.plan())
        closure.erase(self.carl)
        order.refresh_from_db()
        self.assertEqual(order.subscription_status, "cancelled")
        self.assertIn("the account was erased", order.notes)
        self.assertEqual(PlanPurchase.objects.count(), 1)                                     # the books keep it
