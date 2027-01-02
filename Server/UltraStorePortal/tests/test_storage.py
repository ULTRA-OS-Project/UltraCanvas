"""Cloud storage: the operator's variables, an offer bought by the month and
by the year, what the account may keep then, another size, the end of a
subscription, and an account that leaves."""

from __future__ import annotations

import datetime as dt
import importlib
from decimal import Decimal

from django.apps import apps
from django.core import mail
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.affiliates.models import AffiliateProfile, Attribution, Binding
from ultrastore_portal.billing import payouts
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payment, VatRate
from ultrastore_portal.billing.providers import Report, skrill
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant
from ultrastore_portal.storage import services
from ultrastore_portal.storage.models import StoragePlan, size_text
from ultrastore_portal.store import constants
from ultrastore_portal.store.models import App, AuditEntry, Publisher

from .test_billing import SKRILL
from .test_portal import PASSWORD, ROOT, PortalCase, User

GB = 1024 ** 3
# A storage behind the amounts; nothing here asks it for anything (test_storage_files.py does).
CONNECTED = dict(STORAGE_ENDPOINT="http://127.0.0.1:9", STORAGE_BUCKET="files", STORAGE_ACCESS_KEY_ID="key", STORAGE_SECRET_ACCESS_KEY="secret")


class StorageCase(PortalCase):
    provider = dict(PAYMENT_PROVIDER="test", RESTRICTED_SECRET="link-secret")
    storage = CONNECTED

    def setUp(self):
        super().setUp()
        override = override_settings(**self.provider, **self.storage)
        override.enable()
        self.addCleanup(override.disable)
        self.carl = User.objects.create_user("carl@example.org", PASSWORD, name="Carl", email_verified=True)
        StoragePlan.objects.all().delete()   # the first offers (FirstOffersTests): a test names its own

    def offer(self, gigabytes=100, monthly="1.99", yearly="19.90", active=True, title="") -> StoragePlan:
        """The one offer of this size, made or changed."""
        return services.save_plan(str(gigabytes), title, monthly, yearly, active, self.operator, plan=StoragePlan.objects.filter(gigabytes=gigabytes).first())

    def token(self, user, scope="openid") -> dict:
        grant = Grant.objects.create(user=user, client=Client.objects.get(client_id="ultraaccount"), scope=scope, auth_time=timezone.now())
        return {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}

    def mine(self, user=None) -> dict:
        return self.client.get("/v1/storage", headers=self.token(user or self.carl)).json()

    def pay(self, order: Order, **report) -> Order:
        """The provider's report on this order's first payment."""
        with self.captureOnCommitCallbacks(execute=True):
            billing.apply(billing.test_report(order, **report))
        order.refresh_from_db()
        return order

    def bought(self, gigabytes=100, pricing="monthly", user=None) -> Order:
        return self.pay(services.buy(user or self.carl, StoragePlan.objects.get(gigabytes=gigabytes), pricing))

    def on_day(self, day: dt.date):
        """The storage of the account as that day will find it."""
        original = services.timezone.localdate
        self.addCleanup(setattr, services.timezone, "localdate", original)
        services.timezone.localdate = lambda *args: day


class VariableTests(StorageCase):
    def test_nothing_is_offered_until_the_operator_offers_it(self):
        self.assertContains(self.client.get("/storage/"), "<b>5 GB</b> free")
        self.assertEqual(self.client.get("/v1/storage/plans").json(), {"free_bytes": 5 * GB, "currency": "EUR", "url": ROOT + "/storage/", "connected": True, "plans": [],
                                                                           "chatcube": {"free_file_bytes": 0, "paid_file_bytes": 2 * GB}})
        self.assertFalse(App.objects.filter(kind=constants.STORAGE).exists())

    def test_without_a_storage_there_is_nothing_to_sell(self):
        plan = self.offer()
        with override_settings(STORAGE_SECRET_ACCESS_KEY=""):
            plans = self.client.get("/v1/storage/plans").json()
            self.assertEqual((plans["connected"], plans["plans"], services.offers()), (False, [], []))
            with self.assertRaisesMessage(services.Refused, "not offered"):
                services.buy(self.carl, plan, "monthly")
            self.sign_in("carl@example.org")
            self.assertEqual([self.client.get(path).status_code for path in ("/storage/", "/storage/100/monthly/")], [404, 404])
            self.assertNotContains(self.client.get("/account/"), "Cloud storage")
            self.sign_in("operator@example.org")
            self.assertContains(self.client.get("/operator/storage/"), "Missing: ULTRASTORE_PORTAL_STORAGE_SECRET_ACCESS_KEY.")
        self.assertEqual(services.offers(), [plan])

    def test_the_operator_sets_the_free_amount_and_the_offers(self):
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/storage/"), "None: nobody can buy more")
        self.post("/operator/storage/", {"action": "settings", "free_gb": "2,5", "currency": "chf"})
        self.post("/operator/storage/", {"action": "plan", "gigabytes": "100", "monthly": "1,99", "yearly": "19.90", "active": "on"})
        self.post("/operator/storage/", {"action": "plan", "gigabytes": "2048", "monthly": "", "yearly": "89", "active": "on"})
        page = self.client.get("/operator/storage/")
        self.assertContains(page, "2 TB")
        self.assertContains(page, 'value="2.5"')
        self.client.logout()
        plans = self.client.get("/v1/storage/plans").json()
        self.assertEqual((plans["free_bytes"], plans["currency"]), (5 * GB // 2, "CHF"))
        self.assertEqual(plans["plans"], [
            {"gigabytes": 100, "bytes": 100 * GB, "name": "100 GB", "monthly": "1.99", "yearly": "19.90"},
            {"gigabytes": 2048, "bytes": 2048 * GB, "name": "2 TB", "yearly": "89.00"}])
        shown = self.client.get("/storage/")
        self.assertContains(shown, "2.5 GB")
        self.assertContains(shown, "/storage/100/monthly/")
        self.assertNotContains(shown, "/storage/2048/monthly/")
        self.assertEqual({e.action for e in AuditEntry.objects.filter(target_kind="storage", actor=self.operator)}, {"storage.setting", "storage.plan"})

        # Another price for it; without the tick it is not offered.
        self.sign_in("operator@example.org")
        self.post("/operator/storage/", {"action": "plan", "plan": StoragePlan.objects.get(gigabytes=100).pk, "gigabytes": "100", "monthly": "2.49", "yearly": ""})
        self.assertEqual([p["name"] for p in self.client.get("/v1/storage/plans").json()["plans"]], ["2 TB"])
        plan = StoragePlan.objects.get(gigabytes=100)
        self.assertEqual((plan.monthly, plan.yearly, plan.active), (Decimal("2.49"), None, False))

    def test_what_is_no_amount_and_no_price_is_refused(self):
        self.sign_in("operator@example.org")
        for free in ("-1", "much", "NaN", "Infinity", "", "1000001"):
            self.assertContains(self.client.post("/operator/storage/", {"action": "settings", "free_gb": free, "currency": "EUR"}, follow=True), "The free amount is a number")
        self.assertContains(self.client.post("/operator/storage/", {"action": "settings", "free_gb": "5", "currency": "euro"}, follow=True), "three letters")
        self.assertEqual((services.setting("free_gb"), services.setting("currency")), ("5", "EUR"))
        for size, monthly, why in (("0", "1", "size"), ("1.5", "1", "size"), ("1000001", "1", "size"), ("", "1", "size"), ("10", "0", "price"),
                                   ("10", "-1", "price"), ("10", "1.999", "price"), ("10", "NaN", "price"), ("10", "1e9", "price"), ("10", "", "needs a price")):
            answer = self.client.post("/operator/storage/", {"action": "plan", "gigabytes": size, "monthly": monthly, "active": "on"}, follow=True)
            self.assertContains(answer, why, msg_prefix=f"{size} at {monthly}")
        self.assertFalse(StoragePlan.objects.exists())

    def test_only_who_manages_the_money_changes_them(self):
        auditor = User.objects.create_user("audit@example.org", PASSWORD, email_verified=True, is_staff=True, operator_roles=["auditor"])
        self.sign_in(auditor.email)
        self.assertNotContains(self.client.get("/operator/storage/"), "Offer it")
        self.client.post("/operator/storage/", {"action": "plan", "gigabytes": "100", "monthly": "1", "active": "on"})
        self.assertFalse(StoragePlan.objects.exists())
        self.sign_in("carl@example.org")
        self.assertEqual(self.client.get("/operator/storage/").status_code, 403)

    def test_an_offer_no_larger_than_the_free_amount_is_not_shown(self):
        self.offer(50)
        self.offer(200)
        services.set_setting("free_gb", "50", self.operator)
        self.assertEqual([p.gigabytes for p in services.offers()], [200])
        with override_settings(PAYMENT_PROVIDER=""):   # a store that cannot sell offers nothing
            self.assertEqual(services.offers(), [])

    def test_sizes_as_they_are_read(self):
        self.assertEqual([size_text(n) for n in (Decimal("0.5"), 5, 100, 1000, 1024, 1536, 2048)], ["0.5 GB", "5 GB", "100 GB", "1000 GB", "1 TB", "1536 GB", "2 TB"])


class FirstOffersTests(PortalCase):
    """What the portal comes with (migrations/0006_first_offers.py)."""

    def test_the_offers_a_new_portal_has(self):
        with override_settings(PAYMENT_PROVIDER="test", RESTRICTED_SECRET="link-secret", **CONNECTED):
            plans = self.client.get("/v1/storage/plans").json()
            page = self.client.get("/storage/")
        self.assertEqual((plans["free_bytes"], plans["currency"]), (5 * GB, "EUR"))
        self.assertEqual([(p["name"], p["bytes"], p["monthly"], "yearly" in p) for p in plans["plans"]], [
            ("Mini, 20 GB", 20 * GB, "0.99", False), ("Basic, 100 GB", 100 * GB, "2.49", False), ("Plus, 500 GB", 500 * GB, "9.99", False),
            ("Premium, 1 TB", 1024 * GB, "19.99", False), ("Business, 2 TB", 2048 * GB, "35.99", False),
            ("Business Pro, 10 TB", 10240 * GB, "179.99", False)])
        self.assertContains(page, "<b>Business Pro</b>")
        self.assertContains(page, "179.99 EUR")
        self.assertContains(page, "<b>Free</b>")
        self.assertNotContains(page, "By the year")   # nothing is sold by it

    def test_an_offer_the_operator_has_already_stays(self):
        seed = importlib.import_module("ultrastore_portal.storage.migrations.0006_first_offers").seed
        StoragePlan.objects.exclude(gigabytes=100).delete()
        StoragePlan.objects.update(title="Mine", monthly=Decimal("4.44"), active=False)
        seed(apps, None)
        self.assertEqual(StoragePlan.objects.count(), 6)
        plan = StoragePlan.objects.get(gigabytes=100)
        self.assertEqual((plan.title, plan.monthly, plan.active), ("Mine", Decimal("4.44"), False))


class NameTests(StorageCase):
    def test_an_offer_s_name(self):
        self.sign_in("operator@example.org")
        self.post("/operator/storage/", {"action": "plan", "gigabytes": "100", "title": " Basic  one ", "monthly": "2.49", "yearly": "24.90", "active": "on"})
        self.assertContains(self.client.get("/operator/storage/"), 'value="Basic one"')
        self.assertContains(self.client.post("/operator/storage/", {"action": "plan", "gigabytes": "200", "title": "x" * 41, "monthly": "2.49", "active": "on"}, follow=True),
                            "at most 40 characters")
        self.sign_in("carl@example.org")
        shown = self.client.get("/storage/")
        self.assertContains(shown, "<b>Basic one</b>")
        self.assertContains(shown, "By the year")
        self.assertContains(self.client.get("/storage/100/monthly/"), "Cloud storage: Basic one, 100 GB")

    def test_what_was_bought_keeps_its_name(self):
        self.offer(title="Basic")
        order = self.bought()
        self.assertEqual(order.app_name, "Cloud storage Basic, 100 GB")
        self.offer(title="Other")
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/"), "<b>Basic, 100 GB</b>")
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get(f"/operator/storage/accounts/{self.carl.pk}/"), "Basic, 100 GB")


class BuyingTests(StorageCase):
    def test_bought_by_the_month_from_the_page(self):
        self.offer()
        self.assertEqual(self.mine(), {"limit_bytes": 5 * GB, "free_bytes": 5 * GB, "url": ROOT + "/storage/", "used_bytes": 0, "connected": True, "chatcube": {"file_bytes": 0}, "paid": []})
        self.assertIn("signin", self.client.get("/storage/100/monthly/")["Location"])   # an account it is for
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/100/monthly/"), "1.99 EUR now and every month")
        going = self.client.post("/storage/100/monthly/")
        order = Order.objects.get()
        self.assertRedirects(going, f"/pay/{order.public_id}/", fetch_redirect_response=False)
        self.assertEqual((order.buyer, order.app_name, order.amount, order.cycle, order.payer_email), (self.carl, "Cloud storage 100 GB", Decimal("1.99"), "month", "carl@example.org"))
        self.assertEqual(self.mine()["limit_bytes"], 5 * GB)                             # not before it is paid
        self.assertContains(self.client.get(f"/pay/{order.public_id}/"), "Cloud storage 100 GB")
        self.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        until = billing.add_cycle(timezone.localdate(), "month")
        self.assertEqual(self.mine(), {"limit_bytes": 100 * GB, "free_bytes": 5 * GB, "url": ROOT + "/storage/", "used_bytes": 0, "connected": True, "chatcube": {"file_bytes": 2 * GB},
                                       "paid": [{"gigabytes": 100, "bytes": 100 * GB, "cycle": "month", "paid_until": until.isoformat(), "renews": True}]})
        # The order's page, the mail and the storage page speak of storage, not of an app to install.
        page = self.client.get(f"/pay/{order.public_id}/return/", follow=True)
        self.assertContains(page, "may keep 100 GB online")
        self.assertNotContains(page, "Install it")
        self.assertNotContains(page, "licence.ulic")
        self.assertIn("your account has the storage already", mail.outbox[-1].body)
        self.assertNotIn("licence", mail.outbox[-1].body)
        page = self.client.get("/storage/")
        self.assertContains(page, "has <b>100 GB</b>")
        self.assertContains(page, "Yours", count=1)                                       # what is paid for is not offered again
        self.assertNotContains(page, "/storage/100/monthly/")
        self.assertContains(page, "/storage/100/yearly/")
        self.assertContains(self.client.get("/account/"), "Cloud storage</a>: 100 GB")
        self.assertContains(self.client.get("/v1/orders/%s/receipt?secret=%s" % (order.public_id, order.secret)), "Cloud storage 100 GB")
        self.assertEqual(self.mine(self.operator)["limit_bytes"], 5 * GB)                 # it is Carl's alone

    def test_by_the_year_renewed_and_over(self):
        self.offer()
        order = self.bought(pricing="yearly")
        today = timezone.localdate()
        self.assertEqual((order.amount, order.paid_until), (Decimal("19.90"), billing.add_cycle(today, "year")))
        # The offer's new price and its end are for new buyers: this one is renewed as it was bought.
        self.offer(yearly="29.90", active=False)
        billing.apply(billing.test_report(order, Report.RENEWED))
        order.refresh_from_db()
        self.assertEqual((order.payments.last().amount, order.paid_until), (Decimal("19.90"), billing.add_cycle(billing.add_cycle(today, "year"), "year")))
        self.assertEqual(self.mine()["limit_bytes"], 100 * GB)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/"), "19.90 EUR every year")        # its page is there though nothing is offered
        # Cancelled it lasts as long as it is paid for (and the grace), then the free amount is left.
        self.client.post(f"/orders/{order.public_id}/unsubscribe/?secret={order.secret}")
        self.assertEqual((self.mine()["limit_bytes"], self.mine()["paid"][0]["renews"]), (100 * GB, False))
        order.refresh_from_db()
        self.on_day(order.valid_until)
        self.assertEqual(len(services.purchases(self.carl)), 1)
        self.on_day(order.valid_until + dt.timedelta(days=1))
        self.assertEqual(services.limit_gigabytes(self.carl, services.purchases(self.carl)), 5)

    def test_one_that_ran_out_without_a_word_gives_nothing_and_can_be_cancelled(self):
        self.offer()
        order = self.bought()
        Order.objects.filter(pk=order.pk).update(paid_until=dt.date(2026, 1, 1), valid_until=dt.date(2026, 1, 8))
        self.assertEqual((self.mine()["limit_bytes"], self.mine()["paid"]), (5 * GB, []))
        self.sign_in("carl@example.org")
        page = self.client.get("/storage/")
        self.assertContains(page, "has <b>5 GB</b>, free")
        self.assertContains(page, "ended on 1 January 2026")
        self.assertContains(page, "/storage/100/monthly/")                                # and bought anew
        self.assertContains(self.client.get("/account/leave/"), "pays for cloud storage")
        self.client.post(f"/orders/{order.public_id}/unsubscribe/?secret={order.secret}")
        self.assertNotContains(self.client.get("/storage/"), "ended on")
        self.assertNotContains(self.client.get("/account/leave/"), "pays for cloud storage")

    def test_another_size_replaces_the_one_before(self):
        self.offer(100)
        self.offer(1024, "7.99", "")
        small = self.bought(100)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/1024/monthly/"), "not renewed any more")
        large = self.bought(1024)
        small.refresh_from_db()
        self.assertEqual((small.subscription_status, large.subscription_status), ("cancelled", "active"))
        self.assertIn(f"replaced by order {large.public_id}", small.notes)
        self.assertEqual([(p["gigabytes"], p["renews"]) for p in self.mine()["paid"]], [(1024, True), (100, False)])
        self.assertEqual(self.mine()["limit_bytes"], 1024 * GB)
        # Down again: the larger one stays until its month is over, and is not paid again.
        self.bought(100)
        large.refresh_from_db()
        self.assertEqual((large.subscription_status, self.mine()["limit_bytes"]), ("cancelled", 1024 * GB))

    def test_the_same_again_is_refused_and_the_other_cycle_is_not(self):
        self.offer()
        self.bought()
        with self.assertRaisesMessage(services.Refused, "renewed every month"):
            services.buy(self.carl, StoragePlan.objects.get(), "monthly")
        self.bought(pricing="yearly")
        self.assertEqual([(p["cycle"], p["renews"]) for p in self.mine()["paid"]], [("year", True), ("month", False)])

    def test_what_cannot_be_bought(self):
        self.offer(100, "1.99", "")
        self.offer(200, active=False)
        self.sign_in("carl@example.org")
        for path in ("/storage/100/yearly/", "/storage/200/monthly/", "/storage/300/monthly/", "/storage/100/weekly/", "/storage/99999999999999999999/monthly/"):
            self.assertEqual(self.client.get(path).status_code, 404, path)
        for plan, pricing in ((StoragePlan.objects.get(gigabytes=100), "yearly"), (StoragePlan.objects.get(gigabytes=200), "monthly")):
            with self.assertRaisesMessage(services.Refused, "not offered"):
                services.buy(self.carl, plan, pricing)
        self.assertFalse(Order.objects.exists())

    def test_a_refund_and_a_chargeback_take_it_back(self):
        self.offer()
        billing.refund(self.bought(), self.operator)
        self.assertEqual((self.mine()["limit_bytes"], self.mine()["paid"]), (5 * GB, []))
        order = self.bought()
        self.pay(order, kind=Report.CHARGEBACK, payment=order.provider_transaction)
        self.assertEqual((order.status, self.mine()["limit_bytes"]), (Order.CHARGEBACK, 5 * GB))

    def test_a_token_is_asked_for(self):
        for headers in ({}, {"Authorization": "Bearer nonsense"}):
            answer = self.client.get("/v1/storage", headers=headers)
            self.assertEqual(answer.status_code, 401)
            self.assertIn("no-store", answer["Cache-Control"])
            self.assertIn("invalid_token", answer["WWW-Authenticate"])


class ProviderTests(StorageCase):
    provider = SKRILL

    def test_a_subscription_the_provider_will_not_end_is_said(self):
        """The old subscription is ended at the provider; when that fails the
        new one stands all the same, and the buyer sees both."""
        answers = []
        self.addCleanup(setattr, skrill, "api_call", skrill.api_call)
        skrill.api_call = lambda url, fields: answers.append(fields) or "<?xml version='1.0'?><response><error><error_msg>NO</error_msg></error></response>"

        def paid(order):
            fields = {"merchant_id": "4711", "transaction_id": order.public_id, "mb_transaction_id": "9" + order.public_id[:6], "mb_amount": "1.99",
                      "mb_currency": "EUR", "amount": "1.99", "currency": "EUR", "status": "2", "rec_payment_id": "R" + order.public_id[:6]}
            fields["md5sig"] = skrill.status_signature("4711", order.public_id, "the secret word", "1.99", "EUR", "2")
            with self.captureOnCommitCallbacks(execute=True):
                self.assertEqual(self.client.post("/v1/skrill/status", fields).status_code, 200)
            order.refresh_from_db()
            return order

        small, large = self.offer(100), self.offer(200)
        first = paid(services.buy(self.carl, small, "monthly"))
        self.assertEqual(answers, [])
        with self.assertLogs("ultrastore_portal.storage.services", "WARNING"):
            second = paid(services.buy(self.carl, large, "monthly"))
        first.refresh_from_db()
        self.assertEqual((first.subscription_status, second.subscription_status), ("active", "active"))
        self.assertIn("to be cancelled by hand", first.notes)
        self.assertTrue(answers)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/"), "paying for more than one amount")


class MoneyTests(StorageCase):
    def test_the_net_is_the_stores_and_nobody_is_paid_out(self):
        self.offer(monthly="11.90")
        with override_settings(SELLER_NAME="ULTRA OS", SELLER_ADDRESS="Street 1|10000 City", SELLER_VAT_ID="DE1", SELLER_COUNTRY="DE"):
            VatRate.objects.update_or_create(country="DE", valid_from=dt.date(2020, 1, 1), defaults={"percent": 19})
            VatRate.objects.filter(country="DE").exclude(valid_from=dt.date(2020, 1, 1)).delete()
            self.sign_in("carl@example.org")
            self.assertContains(self.client.post("/storage/100/monthly/"), "This field is required")   # the country the tax goes by
            self.client.post("/storage/100/monthly/", {"country": "DE"})
            self.pay(Order.objects.get())
        payment = Payment.objects.get()
        self.assertEqual((payment.vat_amount, payment.store_fee, payment.publisher_share, payment.fee_percent), (Decimal("1.90"), Decimal("10.00"), 0, 100))
        self.assertIn("Cloud storage 100 GB", payment.invoice.description)
        Payment.objects.update(at=timezone.now() - dt.timedelta(days=90))
        self.assertEqual(payouts.build(timezone.localdate()), [])

    def test_no_affiliate_earns_on_it(self):
        with override_settings(AFFILIATES=True):
            anna = User.objects.create_user("anna@example.org", PASSWORD, email_verified=True)
            profile = AffiliateProfile.objects.create(user=anna, handle="anna", state=AffiliateProfile.ACTIVE)
            Binding.objects.create(customer=self.carl, affiliate=profile)
            self.offer()
            self.bought()
        self.assertFalse(Attribution.objects.exists())

    def test_its_row_is_in_no_list_and_no_other_checkout(self):
        self.offer()
        self.bought()
        row = App.objects.get(kind=constants.STORAGE)
        self.assertEqual((row.app_id, row.publisher.members.count(), services.listing()), (services.LISTING_ID, 0, row))
        self.assertFalse(App.objects.public().filter(pk=row.pk).exists())
        for path in (f"/v1/apps/{row.app_id}", f"/v1/products/{row.app_id}", f"/apps/{row.app_id}/", f"/market/p/{row.app_id}/"):
            self.assertEqual(self.client.get(path).status_code, 404, path)
        self.assertEqual(self.client.post("/v1/checkout", {"app": row.app_id}, content_type="application/json").status_code, 404)
        self.sign_in("operator@example.org")
        self.assertNotContains(self.client.get("/operator/apps/"), row.app_id)
        self.assertContains(self.client.get("/operator/orders/"), "Cloud storage 100 GB")
        self.assertContains(self.client.get(f"/operator/orders/{Order.objects.get().pk}/"), "Cloud storage 100 GB")

    def test_its_names_taken_already_stop_nobody(self):
        publisher = self.make_publisher(slug=services.PUBLISHER_SLUG)
        self.make_app(publisher, services.LISTING_ID)
        row = services.listing()
        self.assertEqual((row.app_id, row.publisher.slug), (services.LISTING_ID + "-2", services.PUBLISHER_SLUG + "-2"))
        self.assertEqual(Publisher.objects.get(slug=services.PUBLISHER_SLUG).apps.count(), 1)


class LeavingTests(StorageCase):
    def test_an_account_leaves_once_nothing_is_renewed(self):
        self.offer()
        order = self.bought()
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/account/leave/"), "pays for cloud storage")
        self.client.post(f"/orders/{order.public_id}/unsubscribe/?secret={order.secret}")
        self.assertNotContains(self.client.get("/account/leave/"), "pays for cloud storage")
        closure.request_deletion(self.carl)
        with self.assertRaisesMessage(services.Refused, "being deleted"):
            services.buy(self.carl, StoragePlan.objects.get(), "monthly")

    def test_an_erased_account_pays_for_nothing(self):
        self.offer()
        order = self.bought()
        closure.erase(self.carl)
        order.refresh_from_db()
        self.assertEqual(order.subscription_status, "cancelled")
        self.assertIn("the account was erased", order.notes)
