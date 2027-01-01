"""UltraAffiliates: becoming an affiliate, a link to a product, what a sale
earns from the store's fee and from the publisher's boost, the
superaffiliate's share, what a refund takes back, a block and a ban; the
customer's binding; the holdback, the monthly payout and its statement."""

from __future__ import annotations

import datetime as dt
import hashlib
import io
import re
import runpy
from decimal import Decimal
from unittest import mock
from urllib.error import URLError
from urllib.parse import parse_qs, urlsplit

from django.core import mail
from django.core.cache import cache
from django.core.exceptions import ImproperlyConfigured
from django.core.management import call_command
from django.db.models import Sum
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal import qr
from ultrastore_portal import settings as portal_settings
from ultrastore_portal.accounts import closure
from ultrastore_portal.accounts.models import Counted, User
from ultrastore_portal import texts
from ultrastore_portal.affiliates import documents, services, stats, verification
from ultrastore_portal.affiliates.models import (AffiliatePayout, AffiliateProfile, AffiliateReport, Attribution, Binding, Boost, Click, ClickDay,
                                                Commission, Holdback, OrderVisit, Sanction, TextSent)
from ultrastore_portal.billing import payouts
from ultrastore_portal.billing import services as billing
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant
from ultrastore_portal.billing.models import Order, Payment
from ultrastore_portal.store.models import AuditEntry, PublisherMember
from ultrastore_portal.verify import people
from ultrastore_portal.verify import services as verify
from ultrastore_portal.verify.models import Proof

from .test_billing import SKRILL, BillingCase
from .test_portal import PASSWORD

D = Decimal
BORN = dt.date(1990, 5, 17)
VERIFY = override_settings(VERIFY=True, VERIFY_KEY="5a" * 32)   # UltraVerify switched on, which the cases are set up without
BUDGETSMS = {"BUDGETSMS_USERNAME": "ultraosdev", "BUDGETSMS_USERID": "123456", "BUDGETSMS_HANDLE": "s3cret"}


def budgetsms_answers(answer):
    """BudgetSMS stands in: an HTTP 200 with this text, or an exception raised."""
    return mock.patch("urllib.request.urlopen", side_effect=[answer if isinstance(answer, Exception) else io.BytesIO(answer)])


# The cases below run with nothing held back and a payout from one cent, so
# that each says what it is about; MoneyRulesTests runs with the programme's
# own numbers - 5 % for six months, and 25.00.
@override_settings(AFFILIATES=True, AFFILIATE_HOLDBACK_PERCENT=Decimal("0"), AFFILIATE_PAYOUT_MINIMUM=Decimal("0.01"))
class AffiliateCase(BillingCase):
    def setUp(self):
        super().setUp()
        texts.outbox.clear()
        self.anna = self.affiliate("anna")

    def approve(self) -> int:
        """The approval period is over for everything pending."""
        Commission.objects.filter(state="pending").update(approve_after=timezone.localdate())
        return services.approve_due()

    def money(self, profile: AffiliateProfile | None = None, currency: str = "EUR") -> tuple:
        """Pending, held back, the balance, in a payout to pay, paid."""
        row = next((r for r in services.sums(profile or self.anna) if r["currency"] == currency), None)
        return tuple(row[name] for name in ("pending", "held", "balance", "to_pay", "paid")) if row else ()

    def pay(self, profile: AffiliateProfile | None = None, reference: str = "SEPA 1") -> list[AffiliatePayout]:
        """The payouts for what is due today, made and marked paid."""
        return [services.mark_paid(payout, self.operator, reference) for payout in services.build(timezone.localdate(), self.operator, profile or self.anna)]

    def affiliate(self, handle: str, *, active: bool = True, recruiter: str = "") -> AffiliateProfile:
        user = User.objects.create_user(f"{handle}@example.org", PASSWORD, name=handle.title(), email_verified=True)
        profile = services.apply(user, handle=handle, phone="+491701234567", payout_details=f"IBAN of {handle}", recruiter=recruiter)
        if active:
            services.activate(profile, self.operator, id_name=f"{handle.title()} Example", id_birth_date=BORN, id_document="passport",
                              id_country="DE", id_expires=None, phone_confirmed=True)
        return profile

    def follow(self, handle: str = "anna", app_id: str = "org.acme.paid", **headers):
        return self.client.get(f"/r/{handle}/{app_id}/" if app_id else f"/r/{handle}/", headers=headers)

    def buy(self, email: str = "buyer@example.org") -> Payment:
        self.client.post("/apps/org.acme.paid/buy/", {"email": email, "country": "DE"})   # the country only counts with the seller's tax details
        order = Order.objects.order_by("-id").first()
        self.client.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        return Payment.objects.get(order=order, kind="sale")

    def boost(self, percent: str, **fields) -> Boost:
        owner = PublisherMember.objects.get(publisher=self.publisher, role="owner").user
        return services.save_boost(self.publisher, owner, scope=fields.pop("scope", Boost.APP), percent=D(percent),
                                   app=fields.pop("app", self.app), **fields)


class LinkTests(AffiliateCase):
    def test_a_link_to_a_product_earns_the_base_from_the_stores_fee(self):
        self.assertRedirects(self.follow(), "/apps/org.acme.paid/", fetch_redirect_response=False)
        payment = self.buy()
        line = Commission.objects.get()
        # 19.90, no tax configured: 5 % is 0.995, half up. The publisher pays nothing of it.
        self.assertEqual((line.affiliate, line.basis, line.net, line.base_percent, line.boost_percent, line.operator_part, line.merchant_part, line.amount, line.state),
                         (self.anna, "product_link", D("19.90"), D("5"), D("0"), D("1.00"), D("0.00"), D("1.00"), "pending"))
        self.assertEqual(line.approve_after, timezone.localdate() + dt.timedelta(days=30))
        payment.refresh_from_db()
        self.assertEqual((payment.boost_amount, payment.store_fee, payment.publisher_share), (D("0"), D("2.99"), D("16.91")))
        self.assertEqual(Attribution.objects.get().affiliate, self.anna)

    def test_no_link_no_commission_and_a_link_to_the_shop_is_no_product_link(self):
        self.buy()
        self.follow(app_id="")                     # the shop, not the product: counted, and earns nothing in phase 1
        self.buy()
        self.assertEqual((Commission.objects.count(), Click.objects.filter(app__isnull=True).count()), (0, 1))

    def test_the_last_link_to_the_product_wins(self):
        self.affiliate("bert")
        self.follow("anna")
        self.follow("bert")
        self.buy()
        self.assertEqual(Commission.objects.get().affiliate.handle, "bert")

    def test_only_a_person_following_a_link_counts(self):
        self.follow(**{"sec-fetch-dest": "image"})
        self.follow(**{"sec-fetch-dest": "iframe"})
        self.assertEqual(Click.objects.count(), 0)
        self.follow(**{"sec-fetch-dest": "document"})
        self.assertEqual(Click.objects.count(), 1)
        self.assertEqual(self.client.get("/r/anna/org.acme.nothere/").status_code, 404)
        self.assertRedirects(self.follow("nobody"), "/apps/org.acme.paid/", fetch_redirect_response=False)   # an unknown name: no click, no error
        self.assertEqual(Click.objects.count(), 1)
        self.client.get("/r/anna/org.acme.paid/?s=newsletter-may")
        self.assertEqual(Click.objects.first().label, "newsletter-may")

    def test_a_link_counts_for_ninety_days(self):
        self.follow()
        Click.objects.update(at=timezone.now() - dt.timedelta(days=91))
        self.buy()
        self.assertEqual(Commission.objects.count(), 0)
        self.follow()
        Click.objects.filter(pk=Click.objects.first().pk).update(at=timezone.now() - dt.timedelta(days=89))
        self.buy()
        self.assertEqual(Commission.objects.count(), 1)

    def test_who_does_not_earn(self):
        # The buyer themselves.
        self.follow()
        self.buy(email="Anna@Example.org")
        # One of the seller's own people.
        helper = self.affiliate("helper")
        PublisherMember.objects.create(publisher=self.publisher, user=helper.user, role=PublisherMember.ANALYST)
        self.follow("helper")
        self.buy()
        # Someone not active yet, and someone paused.
        self.affiliate("newbie", active=False)
        self.follow("newbie")
        self.buy()
        self.assertEqual((Commission.objects.count(), Click.objects.filter(affiliate__handle="newbie").count()), (0, 0))

    def test_a_client_sends_the_links_token_with_the_checkout(self):
        token = services.record_click(self.anna, self.app).token
        order = self.checkout(ref=token)
        self.client.post(f"/pay/{order['order_id']}/test/", {"outcome": "paid"})
        self.assertEqual(Commission.objects.get().affiliate, self.anna)
        self.checkout(ref="not-a-token")
        self.assertEqual(Attribution.objects.count(), 1)

    @override_settings(AFFILIATES=False)
    def test_switched_off_there_is_nothing(self):
        self.assertEqual(self.follow().status_code, 404)
        self.sign_in("anna@example.org")
        self.assertEqual(self.client.get("/affiliate/").status_code, 404)
        token = Click.objects.create(affiliate=self.anna, app=self.app).token
        order = self.checkout(ref=token)
        self.client.post(f"/pay/{order['order_id']}/test/", {"outcome": "paid"})
        self.assertEqual((Attribution.objects.count(), Commission.objects.count()), (0, 0))


class BoostTests(AffiliateCase):
    def test_the_boost_comes_out_of_the_publishers_share_and_nothing_else_does(self):
        self.boost("10")
        self.follow()
        payment = self.buy()
        line = Commission.objects.get()
        self.assertEqual((line.base_percent, line.boost_percent, line.operator_part, line.merchant_part, line.amount),
                         (D("5"), D("10"), D("1.00"), D("1.99"), D("2.99")))
        payment.refresh_from_db()
        self.assertEqual((payment.boost_amount, payment.publisher_share), (D("1.99"), D("14.92")))   # 16.91 less the boost
        self.assertEqual(payouts.owed(self.publisher), [{"currency": "EUR", "amount": D("14.92"), "payments": 1}])
        # A sale no link brought costs the publisher nothing, boost or no boost.
        self.client.session.flush()
        plain = self.buy()
        self.assertEqual((plain.boost_amount, plain.publisher_share), (D("0"), D("16.91")))

    def test_a_boost_is_one_to_forty_five_percent_and_the_owners_to_set(self):
        for percent in ("0.5", "46", "0", "-3"):
            with self.assertRaises(services.AffiliateError):
                self.boost(percent)
        self.boost("1")
        self.boost("45")
        helper = User.objects.create_user("helper@example.org", PASSWORD, email_verified=True)
        PublisherMember.objects.create(publisher=self.publisher, user=helper, role=PublisherMember.DEVELOPER)
        with self.assertRaises(services.AffiliateError):
            services.save_boost(self.publisher, helper, scope=Boost.ALL, percent=D("5"))
        other = self.make_publisher("other@example.org", "other")
        with self.assertRaises(services.AffiliateError):   # another publisher's app
            services.save_boost(other, PublisherMember.objects.get(publisher=other).user, scope=Boost.APP, percent=D("5"), app=self.app)

    def test_the_most_specific_boost_in_force_counts(self):
        today = timezone.localdate()
        self.boost("3", scope=Boost.ALL, app=None)
        self.assertEqual(services.percent_for(self.app), (D("5"), D("3")))
        self.app.category = "office"
        self.app.save()
        self.boost("7", scope=Boost.CATEGORY, app=None, category="office")
        self.assertEqual(services.percent_for(self.app)[1], D("7"))
        self.boost("20", valid_from=today + dt.timedelta(days=1))          # tomorrow's is tomorrow's
        self.assertEqual(services.percent_for(self.app)[1], D("7"))
        self.assertEqual(services.percent_for(self.app, today + dt.timedelta(days=1))[1], D("20"))
        self.boost("12", valid_until=today - dt.timedelta(days=1))         # over
        self.assertEqual(services.percent_for(self.app)[1], D("7"))
        self.boost("9")
        self.assertEqual(services.percent_for(self.app)[1], D("9"))

    def test_a_boost_changed_after_a_sale_does_not_change_that_sale(self):
        row = self.boost("10")
        self.follow()
        self.buy()
        row.delete()
        self.boost("40")
        self.assertEqual(Commission.objects.get().amount, D("2.99"))

    def test_the_publishers_page(self):
        self.sign_in("dev@example.org")
        page = self.client.get("/console/affiliates/")
        self.assertContains(page, "nothing to switch on")
        self.assertContains(page, "Add a boost")
        self.client.post("/console/affiliates/", {"scope": "app", "app": self.app.pk, "category": "", "percent": "10", "valid_from": "", "valid_until": ""})
        row = Boost.objects.get()
        self.assertEqual((row.percent, row.app), (D("10"), self.app))
        self.assertContains(self.client.post("/console/affiliates/", {"scope": "all", "percent": "60"}), "from 1 to 45 percent")
        self.follow()
        self.buy()
        page = self.client.get("/console/affiliates/")
        self.assertContains(page, "anna")
        self.assertContains(page, "1.99 EUR")
        self.assertNotContains(page, "buyer@example.org")
        sales = self.client.get("/console/sales/")
        self.assertContains(sales, "<b>14.92</b>", html=True)
        helper = User.objects.create_user("helper@example.org", PASSWORD, email_verified=True)
        PublisherMember.objects.create(publisher=self.publisher, user=helper, role=PublisherMember.ANALYST)
        self.sign_in("helper@example.org")
        page = self.client.get("/console/affiliates/")           # another member reads it, and changes nothing
        self.assertNotContains(page, "Add a boost")
        self.client.post("/console/affiliates/", {"delete": row.pk})
        self.assertTrue(Boost.objects.filter(pk=row.pk).exists())
        self.sign_in("dev@example.org")
        self.client.post("/console/affiliates/", {"delete": row.pk})
        self.assertFalse(Boost.objects.filter(pk=row.pk).exists())


class SuperaffiliateTests(AffiliateCase):
    def test_the_superaffiliate_earns_a_share_on_top_one_level_up(self):
        rita = self.affiliate("rita", recruiter="anna")
        tom = self.affiliate("tom", recruiter="rita")
        self.assertEqual((rita.superaffiliate, tom.superaffiliate), (self.anna, rita))
        self.boost("10")
        self.follow("tom")
        self.buy()
        lines = {(line.affiliate.handle, line.basis): line for line in Commission.objects.all()}
        self.assertEqual(set(lines), {("tom", "product_link"), ("rita", "super")})          # anna, two levels up: nothing
        self.assertEqual((lines["tom", "product_link"].amount, lines["rita", "super"].amount), (D("2.99"), D("0.30")))   # 10 % of 2.99, on top
        share = lines["rita", "super"]
        self.assertEqual((share.share_of, share.operator_part, share.merchant_part), (lines["tom", "product_link"], D("0.30"), D("0")))
        self.assertEqual(Payment.objects.get().boost_amount, D("1.99"))                      # the publisher pays the boost and no share
        self.assertEqual(services.cost(), [{"currency": "EUR", "operator": D("1.30"), "merchants": D("1.99"), "total": D("3.29")}])

    def test_a_share_set_for_one_affiliate_and_none(self):
        rita = self.affiliate("rita", recruiter="anna")
        rita.super_percent = D("25")
        rita.save()
        self.follow("rita")
        self.buy()
        self.assertEqual(Commission.objects.get(basis="super").amount, D("0.25"))
        rita.super_percent = D("0")
        rita.save()
        self.follow("rita")
        self.buy()
        self.assertEqual(Commission.objects.filter(basis="super").count(), 1)

    def test_a_recruiting_link_sets_the_superaffiliate_once(self):
        self.client.get("/affiliate/join/anna/")
        user = User.objects.create_user("rita@example.org", PASSWORD, email_verified=True)
        self.sign_in("rita@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Become an affiliate")
        session = self.client.session
        session["affiliate_recruiter"] = "anna"   # the link was followed in this browser
        session.save()
        self.client.post("/affiliate/", {"handle": "rita", "phone": "+49 170 7654321", "website": "", "channels": "a blog", "legal_name": "",
                                         "vat_id": "", "payout_details": "", "accept_terms": "on"})
        rita = AffiliateProfile.objects.get(user=user)
        self.assertEqual((rita.superaffiliate, rita.state, rita.phone), (self.anna, "applied", "+491707654321"))
        with self.assertRaises(services.AffiliateError):
            services.apply(user, handle="rita2", phone="+491700000000")              # one profile per account
        self.assertIsNone(self.affiliate("solo", recruiter="nobody").superaffiliate)
        self.assertIsNone(self.affiliate("late", recruiter="blocked.one").superaffiliate)


class MoneyTests(AffiliateCase):
    def test_pending_then_approved_then_paid(self):
        self.follow()
        self.buy()
        today = timezone.localdate()
        self.assertEqual(self.money(), (D("1.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")))
        self.assertEqual(services.build(today, self.operator), [])                                # pending is not owed yet
        self.assertEqual(services.approve_due(today + dt.timedelta(days=29)), 0)
        self.assertEqual(self.approve(), 1)
        self.assertEqual((Commission.objects.get().approved_on, self.money()), (today, (D("0.00"), D("0.00"), D("1.00"), D("0.00"), D("0.00"))))
        with self.assertRaises(services.AffiliateError):
            services.build(today + dt.timedelta(days=1), self.operator)                           # not for days that have not come
        payout, = services.build(today, self.operator)
        self.assertEqual((payout.amount, payout.details, payout.state, payout.until, payout.regardless), (D("1.00"), "IBAN of anna", "open", today, False))
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("0.00"), D("1.00"), D("0.00")))
        self.assertEqual(services.build(today, self.operator), [])                                # nothing is in two payouts
        with self.assertRaises(services.AffiliateError):
            services.mark_paid(payout, self.operator, "  ")                                       # no reference, not paid
        paid = services.mark_paid(payout, self.operator, "SEPA 17", "November")
        self.assertEqual((paid.state, paid.reference, paid.note, paid.paid_by), ("paid", "SEPA 17", "November", self.operator))
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("0.00"), D("0.00"), D("1.00")))
        with self.assertRaises(services.AffiliateError):
            services.mark_paid(payout, self.operator, "again")                                    # nothing is paid twice
        self.assertEqual((AuditEntry.objects.filter(action="affiliate.payout_made").count(), AuditEntry.objects.filter(action="affiliate.paid").count()), (1, 1))

    def test_the_command(self):
        self.follow()
        self.buy()
        Commission.objects.update(approve_after=timezone.localdate())
        Click.objects.update(at=timezone.now() - dt.timedelta(days=120))
        out = io.StringIO()
        call_command("affiliates", "maintain", stdout=out)
        self.assertIn("1 commission(s) approved, 0 holdback(s) released, 0 block(s) ended, 1 click(s) counted and removed", out.getvalue())
        self.assertEqual((Click.objects.count(), ClickDay.objects.get().clicks), (0, 1))
        out = io.StringIO()
        call_command("affiliates", "owed", stdout=out)
        self.assertIn("anna\t1.00 EUR\theld back 0.00", out.getvalue())
        out = io.StringIO()
        call_command("affiliates", "payouts", "--until", timezone.localdate().isoformat(), stdout=out)
        payout = AffiliatePayout.objects.get()
        self.assertIn(f"{payout.pk}\tanna\t1.00 EUR\tuntil {timezone.localdate()}\n1 payout(s) made", out.getvalue())
        out = io.StringIO()
        call_command("affiliates", "payouts", stdout=out)                       # by default up to the end of last month
        self.assertIn("0 payout(s) made", out.getvalue())
        self.assertEqual(services.default_until(dt.date(2027, 3, 15)), dt.date(2027, 2, 28))
        out = io.StringIO()
        call_command("affiliates", "cost", stdout=out)
        self.assertIn("EUR\t1.00\tfrom the store's fee 1.00\tfrom publishers' boosts 0.00", out.getvalue())


@override_settings(**SKRILL, AFFILIATES=True)
class ReversalTests(AffiliateCase):
    provider = SKRILL

    def test_a_refund_in_parts_takes_everything_back_in_proportion(self):
        rita = self.affiliate("rita", recruiter="anna")
        self.boost("10")
        token = services.record_click(rita, self.app).token
        order = self.checkout(ref=token)
        self.report(order["order_id"])
        found = Order.objects.get(public_id=order["order_id"])
        self.sign_in("operator@example.org")
        self.answers += ["<response><sid>s1</sid></response>", "<response><mb_transaction_id>900200</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{found.pk}/", {"amount": "5.00"})
        part = Payment.objects.get(kind="refund")
        back = {line.basis: line for line in Commission.objects.filter(payment=part)}
        # 5.00 of 19.90: 2.99 * 5 / 19.90 = 0.751 of the commission, 1.99 * 5 / 19.90 = 0.50 of the boost.
        self.assertEqual((back["product_link"].amount, back["product_link"].merchant_part, back["product_link"].state, back["super"].amount),
                         (D("-0.75"), D("-0.50"), "reversal", D("-0.08")))
        self.assertEqual((part.boost_amount, part.signed_boost_amount), (D("0.50"), D("-0.50")))
        self.answers += ["<response><sid>s2</sid></response>", "<response><mb_transaction_id>900201</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{found.pk}/", {"amount": "14.90"})
        for profile in (rita, self.anna):
            self.assertEqual(sum(line.amount for line in Commission.objects.filter(affiliate=profile)), D("0.00"))
        self.assertEqual(sum(line.merchant_part for line in Commission.objects.all()), D("0.00"))
        self.assertEqual(sum(p.signed_publisher_share for p in Payment.objects.all()), D("0.00"))
        self.assertEqual(sum(p.signed_boost_amount for p in Payment.objects.all()), D("0.00"))
        self.assertEqual(sum(line.net for line in Commission.objects.filter(basis="product_link")), D("0.00"))   # and what it was reckoned on

    def test_a_chargeback_after_the_payout_leaves_the_affiliate_owing(self):
        token = services.record_click(self.anna, self.app).token
        order = self.checkout(ref=token)
        self.report(order["order_id"])
        self.approve()
        self.pay()
        self.report(order["order_id"], status="-3")
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("-1.00"), D("0.00"), D("1.00")))
        self.assertEqual(self.pay(), [])                                         # nothing is owed; the next sale makes it up
        again = self.checkout(ref=services.record_click(self.anna, self.app).token)
        self.report(again["order_id"], mb_transaction_id="900300")
        self.approve()
        self.assertEqual((self.money()[2], self.pay()), (D("0.00"), []))


class IdentityTests(AffiliateCase):
    databases = "__all__"

    def test_a_profile_is_active_once_the_phone_and_the_identity_are_proven(self):
        ben = self.affiliate("ben", active=False)
        self.assertEqual((ben.state, ben.identified), ("applied", False))
        services.send_phone_code(ben)
        number, text = texts.outbox[-1]
        self.assertEqual(number, "+491701234567")
        code = text.split()[0]
        self.assertFalse(services.confirm_phone(ben, "000000" if code != "000000" else "111111"))
        self.assertTrue(services.confirm_phone(ben, code))
        self.assertFalse(services.confirm_phone(ben, code))                       # a code is good once
        ben.refresh_from_db()
        self.assertIsNotNone(ben.phone_verified_at)
        facts = dict(id_name="Ben Example", id_birth_date=BORN, id_document="id_card", id_country="at", id_expires=None)
        with self.assertRaises(services.AffiliateError):                          # under eighteen
            services.activate(ben, self.operator, **{**facts, "id_birth_date": timezone.localdate() - dt.timedelta(days=17 * 365)})
        with self.assertRaises(services.AffiliateError):                          # an expired document
            services.activate(ben, self.operator, **{**facts, "id_expires": timezone.localdate() - dt.timedelta(days=1)})
        services.activate(ben, self.operator, **facts)
        ben.refresh_from_db()
        self.assertEqual((ben.state, ben.identified, ben.id_country, ben.id_checked_by), ("active", True, "AT", self.operator))

    def test_one_person_one_profile(self):
        twin = self.affiliate("twin", active=False)
        with self.assertRaises(services.AffiliateError) as refused:
            services.activate(twin, self.operator, id_name="anna example", id_birth_date=BORN, id_document="passport", id_country="de",
                              id_expires=None, phone_confirmed=True)
        self.assertIn("anna", str(refused.exception))

    def verified(self, profile, name="Ben Example", strength=Proof.MET, **changes):
        """UltraVerify's check of an affiliate, as a video call leaves it."""
        people.take_over(profile.user_id, **{**dict(name=name, birthday=BORN, document="id_card", country="AT", expires=None, at=timezone.now(), by=None), **changes})
        Proof.objects.filter(account=profile.user_id, kind=Proof.IDENTITY).update(strength=strength)

    @VERIFY
    def test_with_ultraverify_the_programme_asks_and_writes_nothing_down(self):
        ben = self.affiliate("ben", active=False)
        facts = dict(id_name="Ben Example", id_birth_date=BORN, id_document="id_card", id_country="at", id_expires=None)
        with self.assertRaisesRegex(services.AffiliateError, "UltraVerify checks"):
            services.activate(ben, self.operator, **facts)
        with self.assertRaisesRegex(services.AffiliateError, "not checked yet"):
            services.take_in(ben, self.operator, phone_confirmed=True)
        self.verified(ben, strength=Proof.SEEN)
        with self.assertRaisesRegex(services.AffiliateError, "not checked yet"):    # a look at a document is not enough for a new one
            services.take_in(ben, self.operator, phone_confirmed=True)
        Proof.objects.filter(kind=Proof.IDENTITY).update(strength=Proof.MET)
        with self.assertRaisesRegex(services.AffiliateError, "phone number is not proven"):
            services.take_in(ben, self.operator)
        services.send_phone_code(ben)
        number, text = texts.outbox[-1]
        self.assertEqual(number, "+491701234567")
        self.assertFalse(services.confirm_phone(ben, "nothing"))
        self.assertTrue(services.confirm_phone(ben, text.split()[0]))
        self.assertTrue(people.reached_at(ben.user_id, ben.phone))                  # proven once, for everybody
        services.take_in(ben, self.operator)
        ben.refresh_from_db()
        self.assertEqual((ben.state, ben.identified, ben.id_name, ben.id_birth_date, ben.id_country, ben.id_checked_by), ("active", True, "", None, "", self.operator))
        self.assertEqual(len(ben.person_hash), 64)

    @VERIFY
    def test_with_ultraverify_nobody_under_eighteen(self):
        ben = self.affiliate("ben", active=False)
        self.verified(ben, birthday=timezone.localdate() - dt.timedelta(days=17 * 365))
        with self.assertRaisesRegex(services.AffiliateError, "eighteen or older"):
            services.take_in(ben, self.operator, phone_confirmed=True)

    def test_what_was_written_down_moves_and_is_gone_here(self):
        day = dt.datetime(2026, 3, 4, 12, tzinfo=dt.timezone.utc)
        AffiliateProfile.objects.filter(pk=self.anna.pk).update(id_checked_at=day)
        before = AffiliateProfile.objects.get(pk=self.anna.pk)
        self.assertEqual(services.maintain()["moved"], 0)                           # not before it is switched on
        with VERIFY:
            self.assertEqual((services.maintain()["moved"], services.maintain()["moved"]), (1, 0))
            self.anna.refresh_from_db()
            self.assertEqual((self.anna.id_name, self.anna.id_birth_date, self.anna.id_document, self.anna.id_country, self.anna.id_expires), ("", None, "", "", None))
            self.assertEqual((self.anna.state, self.anna.identified, self.anna.id_checked_at), ("active", True, day))
            proof = verify.checked(self.anna.user_id)
            self.assertEqual((proof.strength, proof.at, proof.by, proof.method), (Proof.SEEN, day, before.id_checked_by_id, "affiliates"))
            self.assertEqual(verify.opened_person(proof)["birthday"], BORN.isoformat())
            self.assertEqual(verify.age_over(self.anna.user_id), 18)
            self.assertTrue(people.reached_at(self.anna.user_id, self.anna.phone))
            twin = self.affiliate("twin", active=False)                              # one person, one profile, as before
            self.verified(twin, name="anna example", country=before.id_country)
            with self.assertRaisesRegex(services.AffiliateError, "anna"):
                services.take_in(twin, self.operator, phone_confirmed=True)

    def test_who_was_checked_and_deleted_it_is_not_written_down_again(self):
        """The programme's own record moves with the first daily run; the
        person may have been met, and gone again, before it."""
        with VERIFY:
            self.verified(self.anna)
            verify.withdraw_identity(self.anna.user)                # their age stays: it is proven
            self.assertEqual(services.maintain()["moved"], 1)
            self.assertEqual((verify.checked(self.anna.user_id), verify.age_over(self.anna.user_id)), (None, 18))
            self.anna.refresh_from_db()
            self.assertEqual((self.anna.id_name, self.anna.id_birth_date), ("", None))

    def test_without_the_key_it_stays_where_it_is(self):
        with VERIFY, override_settings(VERIFY_KEY=""), self.assertLogs("ultrastore_portal.affiliates.verification", "ERROR"):
            self.assertEqual(services.maintain()["moved"], 0)
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.id_name, "Anna Example")

    def test_a_banned_person_stays_known_without_a_name(self):
        services.sanction(self.anna, self.operator, "ban", rule="4", facts="Bought through their own links.")
        closure.erase(User.objects.get(pk=self.anna.user_id))
        with VERIFY:
            services.maintain()
            self.anna.refresh_from_db()
            self.assertEqual((self.anna.id_name, self.anna.id_birth_date, len(self.anna.person_hash)), ("", None, 64))
            self.assertFalse(Proof.objects.exists())
            again = self.affiliate("again", active=False)
            self.verified(again, name="Anna Example", country="DE")
            with self.assertRaisesRegex(services.AffiliateError, "has an affiliate profile already"):
                services.take_in(again, self.operator, phone_confirmed=True)
        again.refresh_from_db()                                                      # nor with UltraVerify off again
        with override_settings(VERIFY_KEY="5a" * 32), self.assertRaisesRegex(services.AffiliateError, "already"):
            services.activate(again, self.operator, id_name="Anna Example", id_birth_date=BORN, id_document="passport", id_country="DE", id_expires=None, phone_confirmed=True)

    def test_who_was_there_before_is_asked_and_goes_on(self):
        with VERIFY:
            mail.outbox.clear()
            with self.captureOnCommitCallbacks(execute=True):
                self.assertEqual(services.maintain()["asked"], 1)
            self.assertEqual([(m.to, "go on being paid" in m.body) for m in mail.outbox], [([self.anna.user.email], True)])
            self.assertTrue(mail.outbox[-1].body.rstrip().endswith("/verify/") or "/verify/\n" in mail.outbox[-1].body, mail.outbox[-1].body)   # the page with what to do
            self.assertEqual(services.maintain()["asked"], 0)
            last = verification.due()
            self.anna.refresh_from_db()
            self.assertEqual((verification.asked_by(self.anna), [p.handle for p in verification.not_met()]), (last, ["anna"]))
            self.client.force_login(self.anna.user)
            self.assertIn("go on being paid", self.client.get("/affiliate/").content.decode())
            with mock.patch("ultrastore_portal.affiliates.verification.timezone.localdate", return_value=last - dt.timedelta(days=20)):
                self.assertEqual((verification.remind(), verification.remind()), (1, 0))
            Proof.objects.filter(account=self.anna.user_id, kind=Proof.IDENTITY).update(strength=Proof.MET)
            self.assertEqual((verification.asked_by(self.anna), verification.not_met()), (None, []))

    @VERIFY
    def test_the_pages_say_what_ultraverify_says(self):
        ben = self.affiliate("ben", active=False)
        AffiliateProfile.objects.filter(pk=ben.pk).update(legal_name="Ben Example")
        self.client.force_login(ben.user)
        self.assertIn("Have your identity checked by UltraVerify", self.client.get("/affiliate/").content.decode())
        address = f"/operator/affiliates/{ben.pk}/"
        self.client.force_login(self.operator)
        page = self.client.get(address).content.decode()
        self.assertIn("meets them in a video call", page)
        self.assertNotIn("review-id_birth_date", page)
        self.verified(ben)
        page = self.client.get(address).content.decode()
        self.assertIn("is the one that was checked", page)
        self.assertNotIn(BORN.isoformat(), page)
        self.client.post(address, {"action": "activate"})
        self.assertEqual(AffiliateProfile.objects.get(pk=ben.pk).state, "applied")   # the number is not proven, and nobody said it is
        self.client.post(address, {"action": "activate", "phone_confirmed": "on"})
        self.assertEqual(AffiliateProfile.objects.get(pk=ben.pk).state, "active")
        self.assertEqual(self.client.get("/operator/affiliates/?state=not_met").content.decode().count('<td class="font-monospace">anna</td>'), 1)

    def test_few_texts_go_to_one_number_and_for_one_profile(self):
        """Every text is the operator's money: three a day to one number
        whoever asks, ten in thirty days for one profile."""
        people = [self.affiliate(name, active=False) for name in ("ben", "cleo", "dan", "eve")]
        for person in people[:3]:                                                # the same number, three profiles
            services.send_phone_code(person)
        with self.assertRaises(services.TooManyTexts) as refused:
            services.send_phone_code(people[3])
        self.assertIn("this number", str(refused.exception))
        self.assertEqual(len(texts.outbox), 3)
        # Another number is another matter - and the number is not kept as itself.
        AffiliateProfile.objects.filter(pk=people[3].pk).update(phone="+491709999999")
        people[3].refresh_from_db()
        services.send_phone_code(people[3])
        self.assertFalse(TextSent.objects.filter(number_digest__contains="1709999999").exists())
        self.assertEqual(TextSent.objects.count(), 4)
        # A day later the number takes texts again; the profile's ten of a month do not come back with it.
        ben = people[0]
        TextSent.objects.update(sent=timezone.now() - dt.timedelta(days=2))
        for n in range(9):
            AffiliateProfile.objects.filter(pk=ben.pk).update(phone=f"+4917088800{n:02d}")
            ben.refresh_from_db()
            services.send_phone_code(ben)
        AffiliateProfile.objects.filter(pk=ben.pk).update(phone="+491708880099")
        ben.refresh_from_db()
        with self.assertRaises(services.TooManyTexts) as refused:
            services.send_phone_code(ben)
        self.assertIn("month", str(refused.exception))
        # What is older than a month is forgotten, and counts no more.
        TextSent.objects.filter(affiliate=ben).update(sent=timezone.now() - dt.timedelta(days=32))
        services.send_phone_code(ben)
        self.assertEqual(TextSent.objects.filter(affiliate=ben).count(), 1)

    @override_settings(TEXTS_PER_DAY=2, TEXTS_ALERT_EMAIL="ops@example.org")
    def test_all_texts_of_a_day_have_an_end_and_the_operator_is_told_once(self):
        people = [self.affiliate(name, active=False) for name in ("ben", "cleo", "dan", "eve")]
        for n, person in enumerate(people):
            AffiliateProfile.objects.filter(pk=person.pk).update(phone=f"+49170777000{n}")
            person.refresh_from_db()
        services.send_phone_code(people[0])
        services.send_phone_code(people[1])
        mail.outbox.clear()
        for person in people[2:]:
            with self.assertRaises(services.TooManyTexts):
                services.send_phone_code(person)
        self.assertEqual(len(texts.outbox), 2)
        self.assertEqual([m.to for m in mail.outbox], [["ops@example.org"]])
        self.assertIn("2 text messages", mail.outbox[0].body)
        self.assertEqual(AuditEntry.objects.filter(action="affiliate.texts_paused").count(), 1)
        # Nothing was written down for a text that did not go.
        self.assertEqual(TextSent.objects.count(), 2)

    def test_the_code_runs_out_and_five_tries_are_all(self):
        ben = self.affiliate("ben", active=False)
        services.send_phone_code(ben)
        code = texts.outbox[-1][1].split()[0]
        for _ in range(5):
            services.confirm_phone(ben, "999999" if code != "999999" else "888888")
        self.assertFalse(services.confirm_phone(ben, code))                       # the right code, too late
        services.send_phone_code(ben)
        code = texts.outbox[-1][1].split()[0]
        AffiliateProfile.objects.filter(pk=ben.pk).update(phone_code_expires=timezone.now() - dt.timedelta(minutes=1))
        ben.refresh_from_db()
        self.assertFalse(services.confirm_phone(ben, code))
        with self.assertRaises(services.AffiliateError):                          # not proven, and the operator did not confirm it
            services.activate(ben, self.operator, id_name="Ben", id_birth_date=BORN, id_document="passport", id_country="DE", id_expires=None)

    def test_the_code_goes_through_budgetsms(self):
        ben = self.affiliate("ben", active=False)
        with override_settings(**BUDGETSMS), budgetsms_answers(b"OK 25487134\n") as asked, self.assertLogs(texts.log, "INFO") as logged:
            services.send_phone_code(ben)
        self.assertEqual(texts.outbox, [])
        url = urlsplit(asked.call_args.args[0])
        self.assertEqual((url.scheme, url.netloc, url.path), ("https", "api.budgetsms.net", "/sendsms/"))
        sent = {name: value for name, (value,) in parse_qs(url.query).items()}
        code = sent["msg"].split()[0]
        self.assertEqual(sent, {"username": "ultraosdev", "userid": "123456", "handle": "s3cret", "from": "UltraStore",
                                "to": "491701234567", "msg": sent["msg"]})        # the number without its plus
        self.assertIn("25487134", logged.output[0])                               # what BudgetSMS asks for when a text did not arrive
        self.assertNotIn("1701234567", logged.output[0])
        self.assertTrue(services.confirm_phone(ben, code))

    def test_the_budgetsms_account_is_whole_and_its_sender_one_it_takes(self):
        def settings_with(**environment):
            with mock.patch.dict("os.environ", {f"ULTRASTORE_PORTAL_{name}": value for name, value in environment.items()}):
                return runpy.run_path(portal_settings.__file__)
        self.assertEqual(settings_with(**BUDGETSMS, BUDGETSMS_FROM="")["BUDGETSMS_FROM"], "UltraStore")
        self.assertEqual(settings_with(**BUDGETSMS, BUDGETSMS_FROM="ULTRAOS")["BUDGETSMS_FROM"], "ULTRAOS")
        for missing in BUDGETSMS:
            with self.subTest(missing=missing), self.assertRaisesMessage(ImproperlyConfigured, "all three, or none"):
                settings_with(**{**BUDGETSMS, missing: ""})
        for sender in ("TwelveLetter", "Ultra Store", "1" * 17):
            with self.subTest(sender=sender), self.assertRaisesMessage(ImproperlyConfigured, "BUDGETSMS_FROM"):
                settings_with(**BUDGETSMS, BUDGETSMS_FROM=sender)

    def test_a_text_budgetsms_did_not_take_is_not_on_its_way(self):
        ben = self.affiliate("ben", active=False)
        self.sign_in("ben@example.org")
        for answer, why in ((b"ERR 1001", "not enough credit"), (b"ERR 2010", "2010"), (b"<html>maintenance</html>", "neither OK nor ERR"),
                            (b"", "neither OK nor ERR"), (URLError("connection refused"), "connection refused")):
            Counted.objects.filter(what="affiliate-text").delete()                # three texts an hour
            with self.subTest(answer=answer), override_settings(**BUDGETSMS), budgetsms_answers(answer), \
                    self.assertLogs(texts.log, "WARNING") as logged:
                self.client.post("/affiliate/phone/")
            page = self.client.get("/affiliate/")
            self.assertContains(page, "The text could not be sent.")
            self.assertNotContains(page, "A code is on its way")
            self.assertIn(why, logged.output[0])
            for private in ("1701234567", "s3cret", "is your code"):
                self.assertNotIn(private, logged.output[0])
                self.assertNotContains(page, "s3cret")
            ben.refresh_from_db()
            self.assertEqual(ben.phone_code_hash, "")                             # no code to guess at

    def test_the_pages_of_becoming_an_affiliate(self):
        User.objects.create_user("carl@example.org", PASSWORD, email_verified=True)
        self.sign_in("carl@example.org")
        taken = self.client.post("/affiliate/", {"handle": "Anna", "phone": "+491700000001", "accept_terms": "on"})
        self.assertContains(taken, "That name is taken.")
        bad = self.client.post("/affiliate/", {"handle": "carl", "phone": "0170 1234", "accept_terms": "on"})
        self.assertContains(bad, "With the country&#x27;s code")
        self.client.post("/affiliate/", {"handle": "carl", "phone": "+491700000001", "accept_terms": "on"})
        carl = AffiliateProfile.objects.get(handle="carl")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Prove your phone number")
        self.assertNotContains(page, "/r/carl/")                                  # no links before the review
        self.client.post("/affiliate/phone/")
        code = texts.outbox[-1][1].split()[0]
        self.client.post("/affiliate/phone/", {"code": code})
        self.assertContains(self.client.get("/affiliate/"), "Your phone number is proven.")
        self.assertEqual(self.follow("carl").status_code, 302)
        self.assertEqual(Click.objects.filter(affiliate=carl).count(), 0)         # not active: the link counts nothing
        # The operator's review.
        self.sign_in("dev@example.org")
        self.assertEqual(self.client.get("/operator/affiliates/").status_code, 403)
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/affiliates/"), "carl")
        self.assertContains(self.client.get(f"/operator/affiliates/{carl.pk}/"), "No picture of it is kept here")
        self.client.post(f"/operator/affiliates/{carl.pk}/", {"action": "activate", "review-id_name": "Carl Example", "review-id_birth_date": "1985-01-02",
                                                               "review-id_document": "passport", "review-id_country": "de", "review-id_expires": ""})
        carl.refresh_from_db()
        self.assertEqual((carl.state, carl.id_name, carl.id_country), ("active", "Carl Example", "DE"))
        self.sign_in("carl@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "/r/carl/org.acme.paid/")
        self.assertContains(page, "/affiliate/join/carl/")
        products = self.client.get("/affiliate/products/?q=paid")
        self.assertContains(products, "<b>5 %</b>", html=True)
        self.assertContains(self.client.get("/affiliate/products/?q=nothing-like-it"), "Nothing found.")


class SanctionTests(AffiliateCase):
    def test_a_blocked_affiliate_earns_nothing_and_has_the_reasons(self):
        self.follow()
        self.buy()
        with self.assertRaises(services.AffiliateError):
            services.sanction(self.anna, self.operator, Sanction.BLOCK, rule="", facts="something")     # no rule named
        until = timezone.localdate() + dt.timedelta(days=14)
        row = services.sanction(self.anna, self.operator, Sanction.BLOCK, rule="Terms 4.2: no advertising on a merchant's name",
                                facts="Search ads on 'Acme' on 3 and 4 November.", evidence="Screenshots, kept by support.", until=until,
                                money="The two sales of those days are taken back.")
        self.anna.refresh_from_db()
        self.assertEqual((self.anna.state, row.decided_by, row.until), ("blocked", self.operator, until))
        self.follow()
        self.buy()
        self.assertEqual((Click.objects.count(), Commission.objects.count()), (1, 1))                    # no new click, no new commission
        self.assertEqual(services.approve_due(timezone.localdate() + dt.timedelta(days=60)), 0)         # what it earned is held
        self.assertEqual(services.build(timezone.localdate(), self.operator), [])
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Your affiliate profile is blocked until")
        self.assertContains(page, "Terms 4.2")
        self.assertContains(page, "Search ads on")
        self.assertNotContains(page, "Screenshots, kept by support.")                                   # the evidence is the operator's to give out
        self.client.post(f"/affiliate/statement/{row.pk}/", {"statement": "That campaign was not mine."})
        row.refresh_from_db()
        self.assertIn("That campaign was not mine.", row.statement)
        self.assertEqual(services.end_blocks(until), 0)
        self.assertEqual(services.end_blocks(until + dt.timedelta(days=1)), 1)                          # its time is over
        self.anna.refresh_from_db()
        self.assertEqual((self.anna.state, [s.kind for s in self.anna.sanctions.all()]), ("active", ["lift", "block"]))

    def test_a_ban_ends_the_relations_and_stays(self):
        rita = self.affiliate("rita", recruiter="anna")
        tom = self.affiliate("tom", recruiter="rita")
        self.sign_in("operator@example.org")
        self.client.post(f"/operator/affiliates/{rita.pk}/", {"action": "sanction", "sanction-kind": "ban", "sanction-rule": "Terms 6: fraud",
                                                               "sanction-facts": "Orders with stolen cards.", "sanction-evidence": "", "sanction-money": ""})
        for profile in (rita, tom):
            profile.refresh_from_db()
        self.assertEqual((rita.state, rita.superaffiliate, tom.superaffiliate), ("banned", None, None))
        with self.assertRaises(services.AffiliateError):
            services.lift(rita, self.operator)                                                         # a ban is not a block
        with self.assertRaises(services.AffiliateError):
            services.sanction(rita, self.operator, Sanction.BLOCK, rule="x", facts="y")
        page = self.client.get(f"/operator/affiliates/{rita.pk}/")
        self.assertContains(page, "Orders with stolen cards.")
        self.assertNotContains(page, "Block or ban</h3>")
        self.assertEqual(AuditEntry.objects.filter(action="affiliate.ban").count(), 1)
        # The same person does not come back as somebody else.
        again = self.affiliate("rita2", active=False)
        with self.assertRaises(services.AffiliateError):
            services.activate(again, self.operator, id_name="Rita Example", id_birth_date=BORN, id_document="passport", id_country="DE",
                              id_expires=None, phone_confirmed=True)

    def test_the_operator_pays_from_the_page(self):
        self.follow()
        self.buy()
        self.approve()
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/affiliates/?state=active"), "1.00 EUR")
        self.client.post(f"/operator/affiliates/{self.anna.pk}/", {"action": "payout"})
        payout = AffiliatePayout.objects.get()
        self.assertEqual((payout.state, payout.amount, payout.created_by), ("open", D("1.00"), self.operator))
        self.assertContains(self.client.get("/operator/affiliates/?state=active"), "Payouts - 1 to pay")
        self.assertContains(self.client.get("/operator/affiliates/payouts/"), "IBAN of anna", count=0)
        page = self.client.get(f"/operator/affiliates/payouts/{payout.pk}/")
        self.assertContains(page, "IBAN of anna")
        self.assertContains(page, "Mark as paid")
        self.client.post(f"/operator/affiliates/payouts/{payout.pk}/", {"reference": "SEPA 99"})
        self.assertEqual(AffiliatePayout.objects.get().reference, "SEPA 99")
        self.assertContains(self.client.get("/operator/affiliates/payouts/?state=paid"), "SEPA 99")
        self.sign_in("anna@example.org")
        self.assertContains(self.client.get("/affiliate/"), "SEPA 99")
        statement = self.client.get(f"/affiliate/payouts/{payout.pk}/")
        self.assertContains(statement, "not a tax document")
        self.assertContains(statement, "SEPA 99")
        self.sign_in("dev@example.org")                                          # nobody else's
        self.assertEqual(self.client.get(f"/affiliate/payouts/{payout.pk}/").status_code, 404)
        self.assertEqual(self.client.get(f"/operator/affiliates/payouts/{payout.pk}/").status_code, 403)


class AccountTests(AffiliateCase):
    def test_the_profile_follows_the_account(self):
        rita = self.affiliate("rita", recruiter="anna")
        closure.close(self.anna.user)
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.state, "closed")
        self.follow()
        self.assertEqual(Click.objects.count(), 0)                    # a closed account's links count nothing
        closure.reactivate(User.objects.get(pk=self.anna.user_id))
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.state, "active")
        AffiliateProfile.objects.filter(pk=self.anna.pk).update(skrill_email="anna@example.org")
        closure.request_deletion(self.anna.user)
        closure.erase(User.objects.get(pk=self.anna.user_id))
        self.anna.refresh_from_db()
        rita.refresh_from_db()
        self.assertEqual((self.anna.state, self.anna.handle, self.anna.phone, self.anna.id_name, self.anna.payout_details + self.anna.skrill_email, rita.superaffiliate),
                         ("closed", f"erased.{self.anna.pk}", "", "", "", None))
        # The name is free again, and the person is nobody the store knows.
        self.assertIsNotNone(self.affiliate("anna"))


class BindingCase(AffiliateCase):
    """Phase 2: orders know their buyer, and a customer is bound to the
    affiliate who brought them."""

    def setUp(self):
        super().setUp()
        self.other = self.make_app(self.publisher, "org.acme.notes", name="Notes", pricing_model="one-time", price="10.00", currency="EUR")
        self.make_release(self.other)
        self.bert = self.affiliate("bert")
        self.carl = User.objects.create_user("carl@example.org", PASSWORD, name="Carl", email_verified=True)

    def purchase(self, buyer, app=None, *, ref: AffiliateProfile | None = None, via: AffiliateProfile | None = None, clicked_days_ago: int = 0) -> Payment:
        """An order by this account, with the link (to the product) or the
        last link (to anything) it followed, paid."""
        app = app or self.app
        def click(profile, target):
            row = services.record_click(profile, target)
            if clicked_days_ago:
                Click.objects.filter(pk=row.pk).update(at=timezone.now() - dt.timedelta(days=clicked_days_ago))
            return row.token
        order = billing.create_order(app.app_id, email=buyer.email if buyer else "guest@example.org", buyer=buyer,
                                     ref=click(ref, app) if ref else "", via=click(via, None) if via else "")
        self.client.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        return Payment.objects.get(order=order, kind="sale")

    def bound_to(self, user) -> str:
        row = services.binding_of(user)
        return f"{row.affiliate.handle}:{row.state}" if row else ""

    def line_of(self, payment: Payment) -> tuple:
        row = Commission.objects.filter(payment=payment).exclude(basis="super").first()
        return (row.affiliate.handle, row.basis, row.amount) if row else ()


class BindingTests(BindingCase):
    def test_somebody_new_who_signs_up_through_a_link_is_that_affiliates_customer(self):
        self.follow("anna", app_id="")                                           # a link to the shop is enough
        self.client.post("/account/signup/", {"name": "Dora", "email": "dora@example.org", "password": PASSWORD, "password_again": PASSWORD})
        dora = User.objects.get(email="dora@example.org")
        row = Binding.objects.get()
        self.assertEqual((row.customer, row.affiliate, row.through, row.state), (dora, self.anna, "signup", "active"))
        self.boost("10")
        first, second = self.purchase(dora), self.purchase(dora, self.other)
        # Everything she buys earns anna the base - 5 % - and no boost: nobody promoted these.
        self.assertEqual((self.line_of(first), self.line_of(second)), (("anna", "bound_customer", D("1.00")), ("anna", "bound_customer", D("0.50"))))
        first.refresh_from_db()
        self.assertEqual((first.boost_amount, first.publisher_share), (D("0"), D("16.91")))   # the publisher pays nothing for it
        self.assertEqual(Commission.objects.get(payment=first).binding, row)
        User.objects.filter(pk=dora.pk).update(email_verified=True)
        self.sign_in("dora@example.org")
        page = self.client.get("/account/")
        self.assertContains(page, "Who referred you")
        self.assertContains(page, "<b>anna</b>", html=True)
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Your customers")
        self.assertContains(page, f"your customer no. {row.pk}")
        self.assertNotContains(page, "dora")                                     # a number, never who

    def test_somebody_new_is_bound_by_the_first_order_and_the_link_earns_its_product(self):
        self.boost("10")
        first = self.purchase(self.carl, ref=self.anna)                           # a link to the product
        self.assertEqual((self.line_of(first), self.bound_to(self.carl)), (("anna", "product_link", D("2.99")), "anna:active"))
        self.assertEqual(Binding.objects.get().through, "first_order")
        later = self.purchase(self.carl, self.other)                             # no link: her customer
        self.assertEqual(self.line_of(later), ("anna", "bound_customer", D("0.50")))

    def test_a_link_to_a_product_wins_that_product_and_the_binding_stays(self):
        self.purchase(self.carl, via=self.anna)                                   # carl is anna's
        self.boost("10")
        won = self.purchase(self.carl, ref=self.bert)                             # bert's link to this very product
        self.assertEqual((self.line_of(won), self.bound_to(self.carl)), (("bert", "product_link", D("2.99")), "anna:active"))
        self.assertEqual(Commission.objects.filter(payment=won).exclude(basis="super").count(), 1)   # one commission, never two
        rest = self.purchase(self.carl, self.other, via=self.bert)                # bert's link to the shop moves nothing
        self.assertEqual((self.line_of(rest), self.bound_to(self.carl)), (("anna", "bound_customer", D("0.50")), "anna:active"))

    def test_a_customer_who_is_buying_cannot_be_claimed(self):
        earlier = self.purchase(self.carl)                                        # no affiliate: carl is nobody's
        self.assertEqual((self.line_of(earlier), self.bound_to(self.carl)), ((), ""))
        again = self.purchase(self.carl, self.other, via=self.bert)
        self.assertEqual((self.line_of(again), self.bound_to(self.carl)), ((), ""))
        linked = self.purchase(self.carl, ref=self.bert)                          # a product link still earns its product
        self.assertEqual((self.line_of(linked), self.bound_to(self.carl)), (("bert", "product_link", D("1.00")), ""))
        # Somebody who bought as a guest under the same address is no new customer either.
        self.purchase(None)
        guest = User.objects.create_user("guest@example.org", PASSWORD, email_verified=True)
        self.assertIsNone(services.signed_up(guest, services.record_click(self.anna, None).token))
        self.purchase(guest, via=self.anna)
        self.assertEqual(self.bound_to(guest), "")

    def test_a_link_counts_for_ninety_days_towards_a_new_customer(self):
        self.purchase(self.carl, via=self.anna, clicked_days_ago=91)
        self.assertEqual(self.bound_to(self.carl), "")
        dora = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.purchase(dora, via=self.anna, clicked_days_ago=89)
        self.assertEqual(self.bound_to(dora), "anna:active")
        old = services.record_click(self.anna, None)
        Click.objects.filter(pk=old.pk).update(at=timezone.now() - dt.timedelta(days=91))
        self.assertIsNone(services.signed_up(User.objects.create_user("eve@example.org", PASSWORD), old.token))

    def test_nobody_is_their_own_customer(self):
        self.purchase(self.anna.user, via=self.anna)
        self.purchase(self.anna.user, ref=self.anna)
        self.assertEqual((Binding.objects.count(), Commission.objects.count()), (0, 0))
        self.assertIsNone(services.signed_up(self.anna.user, services.record_click(self.anna, None).token))

    def test_a_customer_who_stopped_buying_is_won_back(self):
        first = self.purchase(self.carl, via=self.anna)
        seven_months = timezone.now() - dt.timedelta(days=215)
        # Five months without a purchase: still anna's, whatever link he follows.
        Payment.objects.filter(pk=first.pk).update(at=timezone.now() - dt.timedelta(days=150))
        kept = self.purchase(self.carl, self.other, via=self.bert)
        self.assertEqual((self.line_of(kept), self.bound_to(self.carl)), (("anna", "bound_customer", D("0.50")), "anna:active"))
        # Seven months, and a link followed fifteen days before the purchase: too long ago.
        Payment.objects.update(at=seven_months)
        late = self.purchase(self.carl, self.other, via=self.bert, clicked_days_ago=15)
        self.assertEqual((self.line_of(late), self.bound_to(self.carl)), (("anna", "bound_customer", D("0.50")), "anna:active"))
        # Seven months, and bought within the two weeks: bert's from this order on.
        Payment.objects.update(at=seven_months)
        won = self.purchase(self.carl, self.other, via=self.bert, clicked_days_ago=13)
        self.assertEqual((self.line_of(won), self.bound_to(self.carl)), (("bert", "bound_customer", D("0.50")), "bert:active"))
        history = [(b.affiliate.handle, b.state, b.through, b.ended_because) for b in Binding.objects.order_by("id")]
        self.assertEqual(history, [("anna", "ended", "first_order", "won_back"), ("bert", "active", "won_back", "")])
        self.assertEqual(AuditEntry.objects.filter(action="affiliate.bound").count(), 2)

    def test_a_lapsed_customer_with_nobody_is_bound_the_same_way(self):
        first = self.purchase(self.carl)
        Payment.objects.filter(pk=first.pk).update(at=timezone.now() - dt.timedelta(days=215))
        self.purchase(self.carl, self.other, via=self.bert)
        self.assertEqual((self.bound_to(self.carl), Binding.objects.get().through), ("bert:active", "won_back"))

    def test_six_months_are_months(self):
        moment = timezone.now().replace(year=2026, month=8, day=31, hour=12)
        self.assertEqual((services.months_before(moment, 6).month, services.months_before(moment, 6).day), (2, 28))
        self.assertEqual(services.months_before(moment.replace(month=3, day=15), 6).strftime("%Y-%m-%d"), "2025-09-15")

    def test_the_binding_follows_the_customers_account(self):
        first = self.purchase(self.carl, via=self.anna)
        closure.request_deletion(self.carl)                                       # suspended from the request on
        self.assertEqual(self.bound_to(self.carl), "anna:suspended")
        during = self.purchase(self.carl, self.other)
        self.assertEqual(self.line_of(during), ())
        linked = self.purchase(self.carl, ref=self.bert)                          # a product link still earns its product
        self.assertEqual(self.line_of(linked)[:2], ("bert", "product_link"))
        closure.cancel_deletion(self.carl)                                        # and back, to the same affiliate
        self.assertEqual(self.bound_to(self.carl), "anna:active")
        closure.close(self.carl)
        self.assertEqual(self.bound_to(self.carl), "anna:suspended")
        closure.reactivate(User.objects.get(pk=self.carl.pk))
        self.assertEqual(self.bound_to(self.carl), "anna:active")
        closure.request_deletion(self.carl)
        closure.erase(User.objects.get(pk=self.carl.pk))
        self.assertEqual(Binding.objects.count(), 0)                              # gone with the account
        kept = Commission.objects.get(payment=first)
        self.assertEqual((kept.amount, kept.binding), (D("1.00"), None))          # what was earned stays, with nobody behind it

    def test_a_ban_and_an_erased_affiliate_end_their_bindings(self):
        dora = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.purchase(self.carl, via=self.anna)
        self.purchase(dora, via=self.bert)
        services.sanction(self.anna, self.operator, Sanction.BAN, rule="Terms 6", facts="Fraud.")
        self.assertEqual((self.bound_to(self.carl), Binding.objects.get(customer=self.carl).ended_because), ("", "affiliate_banned"))
        self.assertEqual(self.line_of(self.purchase(self.carl, self.other)), ())
        closure.request_deletion(self.bert.user)
        closure.erase(User.objects.get(pk=self.bert.user_id))
        self.assertEqual((self.bound_to(dora), Binding.objects.get(customer=dora).ended_because), ("", "affiliate_erased"))
        # A blocked affiliate's customers stay theirs, and earn them nothing meanwhile.
        eve = User.objects.create_user("eve@example.org", PASSWORD, email_verified=True)
        fred = self.affiliate("fred")
        self.purchase(eve, via=fred)
        services.sanction(fred, self.operator, Sanction.BLOCK, rule="Terms 4", facts="Under review.")
        self.assertEqual((self.bound_to(eve), self.line_of(self.purchase(eve, self.other))), ("fred:active", ()))

    def test_a_referred_customer_who_becomes_an_affiliate_has_their_affiliate_above(self):
        self.purchase(self.carl, via=self.anna)
        profile = services.apply(self.carl, handle="carl", phone="+491700000002", recruiter="bert")   # bert's recruiting link, too
        self.assertEqual(profile.superaffiliate, self.anna)                        # whoever brought the customer brought the affiliate

    def test_the_superaffiliate_shares_in_a_bound_customers_purchase(self):
        rita = self.affiliate("rita", recruiter="anna")
        payment = self.purchase(self.carl, via=rita)
        lines = {(l.affiliate.handle, l.basis): l.amount for l in Commission.objects.filter(payment=payment)}
        self.assertEqual(lines, {("rita", "bound_customer"): D("1.00"), ("anna", "super"): D("0.10")})


class BuyerTests(BindingCase):
    def test_an_order_knows_the_account_that_bought(self):
        guest = self.checkout()
        self.assertIsNone(Order.objects.get(public_id=guest["order_id"]).buyer)   # nobody said who: nobody's, reached by its secret
        client = Client.objects.create(client_id="ultrastore-app", name="UltraStore", redirect_uris="https://store.example/cb")
        grant = Grant.objects.create(user=self.carl, client=client, scope="openid", auth_time=timezone.now())
        token = provider.issue_tokens(grant)["access_token"]
        mine = self.client.post("/v1/checkout", '{"app": "org.acme.paid"}', content_type="application/json", headers={"authorization": f"Bearer {token}"})
        self.assertEqual(Order.objects.get(public_id=mine.json()["order_id"]).buyer, self.carl)
        wrong = self.client.post("/v1/checkout", '{"app": "org.acme.paid"}', content_type="application/json", headers={"authorization": "Bearer nonsense"})
        self.assertEqual((wrong.status_code, Order.objects.get(public_id=wrong.json()["order_id"]).buyer), (200, None))
        self.assertNotIn("buyer", mine.json())                                    # the order's JSON says nothing of who
        self.assertIsNone(provider.person_of(""))
        # The buy page: whoever is signed in.
        self.sign_in("carl@example.org")
        self.client.post("/apps/org.acme.paid/buy/", {"email": "carl@example.org"})
        self.assertEqual(Order.objects.order_by("-id").first().buyer, self.carl)

    def test_a_guests_purchase_becomes_the_accounts_when_its_owner_opens_it_signed_in(self):
        self.client.post("/apps/org.acme.paid/buy/", {"email": "carl@example.org"})
        order = Order.objects.get()
        self.client.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        self.assertIsNone(order.buyer)
        self.sign_in("dev@example.org")                                            # somebody else with the link: not theirs
        self.client.get(f"/orders/{order.public_id}/?secret={order.secret}")
        self.assertIsNone(Order.objects.get(pk=order.pk).buyer)
        self.sign_in("carl@example.org")
        self.client.get(f"/orders/{order.public_id}/?secret={order.secret}")
        self.assertEqual(Order.objects.get(pk=order.pk).buyer, self.carl)

    def test_the_web_buy_page_carries_the_last_link_followed(self):
        self.sign_in("carl@example.org")
        self.follow("anna", app_id="")                                            # to the shop
        self.client.post("/apps/org.acme.paid/buy/", {"email": "carl@example.org"})
        order = Order.objects.get()
        self.assertEqual(OrderVisit.objects.get(order=order).affiliate, self.anna)
        self.client.post(f"/pay/{order.public_id}/test/", {"outcome": "paid"})
        self.assertEqual((self.bound_to(self.carl), self.line_of(Payment.objects.get())), ("anna:active", ("anna", "bound_customer", D("1.00"))))


@override_settings(**SKRILL, AFFILIATES=True)
class BoundRenewalTests(BindingCase):
    provider = SKRILL

    def test_a_bound_customers_subscription_earns_the_base_at_every_renewal(self):
        monthly = self.make_app(self.publisher, "org.acme.monthly", name="Monthly", pricing_model="monthly", price="4.00", currency="EUR")
        self.make_release(monthly)
        self.boost("10", app=monthly, renewals=True)
        order = billing.create_order("org.acme.monthly", email="carl@example.org", buyer=self.carl, via=services.record_click(self.anna, None).token)
        self.report(order.public_id, amount="4.00", rec_payment_id="REC1")
        self.report(order.public_id, amount="4.00", url="/v1/skrill/recurring", mb_transaction_id="900101")
        lines = [(l.payment.kind, l.basis, l.amount, l.merchant_part) for l in Commission.objects.order_by("id")]
        self.assertEqual(lines, [("sale", "bound_customer", D("0.20"), D("0.00")), ("renewal", "bound_customer", D("0.20"), D("0.00"))])
        self.answers.append("<response><result>OK</result></response>")            # Skrill ends the recurring payment
        self.report(order.public_id, status="-3", mb_transaction_id="900100")      # the first payment charged back
        self.assertEqual([fields["action"] for _, fields in self.calls], ["cancel_rec_payment"])
        self.assertEqual(sum(l.amount for l in Commission.objects.filter(affiliate=self.anna)), D("0.20"))

    def test_a_renewal_follows_the_customer(self):
        monthly = self.make_app(self.publisher, "org.acme.monthly", name="Monthly", pricing_model="monthly", price="4.00", currency="EUR")
        self.make_release(monthly)
        order = billing.create_order("org.acme.monthly", email="carl@example.org", buyer=self.carl, via=services.record_click(self.anna, None).token)
        self.report(order.public_id, amount="4.00", rec_payment_id="REC1")
        closure.request_deletion(self.carl)                                        # suspended: this renewal is nobody's
        self.report(order.public_id, amount="4.00", url="/v1/skrill/recurring", mb_transaction_id="900101")
        self.assertEqual(Commission.objects.count(), 1)
        # On the way out he is nobody's new customer either.
        Binding.objects.all().delete()
        other = billing.create_order("org.acme.notes", email="carl@example.org", buyer=self.carl, via=services.record_click(self.bert, None).token)
        self.report(other.public_id, amount="10.00", mb_transaction_id="900200")
        self.assertEqual((self.bound_to(self.carl), Commission.objects.count()), ("", 1))
        closure.cancel_deletion(self.carl)
        services._bind(self.carl, self.bert, Binding.WON_BACK)                     # won back by bert since
        self.report(order.public_id, amount="4.00", url="/v1/skrill/recurring", mb_transaction_id="900102")
        last = Commission.objects.order_by("-id").first()
        self.assertEqual((last.affiliate, last.basis, last.amount, last.payment.kind), (self.bert, "bound_customer", D("0.20"), "renewal"))


@override_settings(**SKRILL, AFFILIATES=True, AFFILIATE_HOLDBACK_PERCENT=Decimal("5"), AFFILIATE_PAYOUT_MINIMUM=Decimal("25.00"))
class MoneyRulesTests(AffiliateCase):
    """Phase 3 with the programme's own numbers: 5 % of an approved
    commission held back for six months from the sale, and a payout a month
    from 25.00 per currency."""
    provider = SKRILL

    def setUp(self):
        super().setUp()
        for app_id, price in (("org.acme.suite", "600.00"), ("org.acme.tool", "200.00")):
            self.make_release(self.make_app(self.publisher, app_id, name=app_id.rsplit(".", 1)[1].title(), pricing_model="one-time", price=price,
                                            currency="EUR"))
        self.number = 910000

    def sale(self, app_id: str = "org.acme.suite", amount: str = "600.00", *, affiliate: AffiliateProfile | None = None, days_ago: int = 0) -> Order:
        """A sale an affiliate's link brought, paid so many days ago."""
        app = self.app.__class__.objects.get(app_id=app_id)
        order = billing.create_order(app_id, email="buyer@example.org", ref=services.record_click(affiliate or self.anna, app).token)
        self.number += 1
        self.report(order.public_id, amount=amount, mb_transaction_id=str(self.number))
        if days_ago:
            Payment.objects.filter(order=order).update(at=timezone.now() - dt.timedelta(days=days_ago))
        return order

    def test_five_percent_are_held_for_six_months_from_the_sale(self):
        order = self.sale("org.acme.tool", "200.00")                             # a commission of 10.00
        self.assertEqual(self.money(), (D("10.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")))
        self.assertEqual((self.approve(), Holdback.objects.count()), (1, 1))
        held = Holdback.objects.get()
        paid_on = timezone.localtime(Payment.objects.get(order=order).at).date()
        self.assertEqual((held.amount, held.percent, held.release_on, held.released_on), (D("0.50"), D("5"), services.months_after(paid_on, 6), None))
        # 9.50 in the balance, 0.50 held - and the statistics say when it comes.
        row = services.sums(self.anna)[0]
        self.assertEqual((row["balance"], row["held"], row["next_release"], row["next_release_amount"], row["payable"]),
                         (D("9.50"), D("0.50"), held.release_on, D("0.50"), False))
        self.assertEqual(services.release_due(held.release_on - dt.timedelta(days=1)), 0)
        self.assertEqual(services.release_due(held.release_on), 1)
        self.assertEqual(services.release_due(held.release_on), 0)
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Held back, EUR")
        self.assertContains(page, "5 % are held back for 6 months")
        self.assertContains(page, "Paid from 25.00; carried until then.")

    def test_six_months_are_months(self):
        self.assertEqual(services.months_after(dt.date(2026, 8, 31), 6), dt.date(2027, 2, 28))
        self.assertEqual(services.months_after(dt.date(2026, 11, 26), 6), dt.date(2027, 5, 26))
        self.assertEqual(services.months_before(dt.date(2027, 1, 15), 6), dt.date(2026, 7, 15))

    def test_a_late_chargeback_comes_out_of_the_holdback_first(self):
        order = self.sale("org.acme.tool", "200.00", days_ago=100)                # the fourth month
        self.approve()
        self.report(order.public_id, status="-3", amount="200.00", mb_transaction_id=str(self.number))
        back = Commission.objects.get(state="reversal")
        self.assertEqual((back.amount, back.from_holdback, back.payable, back.reverses, Holdback.objects.get().left),
                         (D("-10.00"), D("0.50"), D("-9.50"), Commission.objects.get(state="approved"), D("0.00")))
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")))
        Holdback.objects.update(release_on=timezone.localdate())
        services.release_due()
        self.assertEqual((self.money(), self.pay()), ((D("0.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")), []))   # nothing is left to release

    def test_a_refund_in_part_takes_its_part_of_the_holdback(self):
        order = self.sale(days_ago=40)                                            # 30.00: 28.50 and 1.50
        self.approve()
        found = Order.objects.get(pk=order.pk)
        self.sign_in("operator@example.org")
        self.answers += ["<response><sid>s1</sid></response>", "<response><mb_transaction_id>900200</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{found.pk}/", {"amount": "20.00"})    # a thirtieth: 1.00 of the commission
        back = Commission.objects.get(state="reversal")
        self.assertEqual((back.amount, back.from_holdback, Holdback.objects.get().left), (D("-1.00"), D("1.00"), D("0.50")))
        self.assertEqual(self.money(), (D("0.00"), D("0.50"), D("28.50"), D("0.00"), D("0.00")))
        self.answers += ["<response><sid>s2</sid></response>", "<response><mb_transaction_id>900201</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{found.pk}/", {"amount": "60.00"})    # 3.00 more: 0.50 from what is held, 2.50 off the balance
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("26.00"), D("0.00"), D("0.00")))

    def test_a_refund_before_the_approval_leaves_less_to_hold(self):
        order = self.sale()
        self.sign_in("operator@example.org")
        self.answers += ["<response><sid>s1</sid></response>", "<response><mb_transaction_id>900200</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{order.pk}/", {"amount": "300.00"})   # half
        self.assertEqual(self.money(), (D("15.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")))    # pending together, not owed apart
        self.approve()
        self.assertEqual((Holdback.objects.get().amount, self.money()), (D("0.75"), (D("0.00"), D("0.75"), D("14.25"), D("0.00"), D("0.00"))))
        self.answers += ["<response><sid>s2</sid></response>", "<response><mb_transaction_id>900201</mb_transaction_id><status>2</status></response>"]
        self.client.post(f"/operator/orders/{order.pk}/", {"amount": "300.00"})   # the rest
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("0.00"), D("0.00"), D("0.00")))
        self.assertEqual(sum(line.amount for line in Commission.objects.all()), D("0.00"))

    def test_a_balance_under_the_minimum_is_carried_to_the_next_month(self):
        self.sale("org.acme.tool", "200.00", days_ago=200)                        # 9.50 and 0.50
        self.approve()
        today = timezone.localdate()
        self.assertEqual((services.build(today, self.operator), self.money()[2]), ([], D("9.50")))
        self.assertEqual(services.owed()[self.anna.pk], [{"currency": "EUR", "sum": D("9.50"), "payable": False}])
        self.sale("org.acme.tool", "200.00", days_ago=40)
        self.approve()
        self.assertEqual(self.money()[2], D("19.00"))
        self.assertEqual(services.build(today, self.operator), [])               # two months' worth, still under it
        self.assertEqual(services.release_due(), 1)                              # the first sale's 0.50, six months on
        self.sale("org.acme.tool", "200.00", days_ago=35)
        self.approve()
        row = services.sums(self.anna)[0]
        self.assertEqual((row["balance"], row["held"], row["payable"]), (D("29.00"), D("1.00"), True))
        payout, = services.build(today, self.operator)
        self.assertEqual((payout.amount, payout.lines.count(), payout.releases.count()), (D("29.00"), 3, 1))
        self.assertEqual(self.money(), (D("0.00"), D("1.00"), D("0.00"), D("29.00"), D("0.00")))
        said = services.statement(payout)
        self.assertEqual((said["commissions"], said["held"], said["taken_back"], said["released"]), (D("30.00"), D("1.50"), D("0.00"), D("0.50")))
        self.sign_in("anna@example.org")
        page = self.client.get(f"/affiliate/payouts/{payout.pk}/")
        self.assertContains(page, "Held back of them")
        self.assertContains(page, "released")
        self.assertContains(self.client.get("/affiliate/"), f"In payout {payout.pk}")

    def test_a_payout_holds_what_was_due_on_its_day_and_no_more(self):
        self.sale(days_ago=70)
        self.approve()
        Commission.objects.update(approved_on=timezone.localdate() - dt.timedelta(days=40))
        self.sale(days_ago=35)
        self.approve()                                                           # approved today
        month_end = timezone.localdate() - dt.timedelta(days=10)
        payout, = services.build(month_end, self.operator)
        self.assertEqual((payout.amount, payout.until, payout.lines.count()), (D("28.50"), month_end, 1))
        self.assertEqual(self.money(), (D("0.00"), D("3.00"), D("28.50"), D("28.50"), D("0.00")))

    def test_the_superaffiliates_share_is_held_like_its_commission(self):
        rita = self.affiliate("rita", recruiter="anna")
        self.sale(affiliate=rita)
        self.approve()
        held = {row.affiliate.handle: row.amount for row in Holdback.objects.all()}
        self.assertEqual(held, {"rita": D("1.50"), "anna": D("0.15")})
        self.assertEqual((self.money(rita), self.money()), ((D("0.00"), D("1.50"), D("28.50"), D("0.00"), D("0.00")),
                                                           (D("0.00"), D("0.15"), D("2.85"), D("0.00"), D("0.00"))))

    def test_an_affiliate_who_leaves_is_paid_whatever_is_owed(self):
        self.sale("org.acme.tool", "200.00", days_ago=40)
        self.approve()
        today = timezone.localdate()
        self.assertEqual(services.build(today, self.operator), [])
        closure.request_deletion(self.anna.user)                                  # on the way out: the minimum does not hold
        self.anna.refresh_from_db()
        self.assertTrue(services.sums(self.anna)[0]["payable"])
        payout, = services.build(today, self.operator)
        self.assertEqual((payout.amount, payout.regardless), (D("9.50"), True))
        # The holdback is paid as it is released, the same way.
        Holdback.objects.update(release_on=today)
        services.release_due()
        late, = services.build(today, self.operator)
        self.assertEqual((late.amount, late.regardless, late.releases.count()), (D("0.50"), True, 1))

    def test_a_blocked_affiliates_money_waits(self):
        self.sale(days_ago=200)
        self.approve()
        payout, = services.build(timezone.localdate(), self.operator)
        self.sale(days_ago=200)
        services.sanction(self.anna, self.operator, Sanction.BLOCK, rule="Terms 4", facts="Under review.")
        with self.assertRaises(services.AffiliateError):
            services.mark_paid(payout, self.operator, "SEPA 5")                   # made before the block, not paid in it
        self.assertEqual((self.approve(), services.release_due(), services.build(timezone.localdate(), self.operator)), (0, 0, []))
        self.assertNotIn(self.anna.pk, services.owed())
        services.lift(self.anna, self.operator)
        self.assertEqual((self.approve(), services.release_due()), (1, 2))
        services.mark_paid(payout, self.operator, "SEPA 5")
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("31.50"), D("0.00"), D("28.50")))

    def test_the_operators_payout_page_makes_the_months_payouts(self):
        self.sale(days_ago=40)
        self.approve()
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/affiliates/payouts/")
        self.assertContains(page, "A balance under 25.00 is carried")
        self.client.post("/operator/affiliates/payouts/", {"until": "not a day"})
        self.assertEqual(AffiliatePayout.objects.count(), 0)
        self.client.post("/operator/affiliates/payouts/", {"until": timezone.localdate().isoformat()})
        payout = AffiliatePayout.objects.get()
        self.assertEqual((payout.amount, payout.state), (D("28.50"), "open"))
        page = self.client.get(f"/operator/affiliates/{self.anna.pk}/")
        self.assertContains(page, "In a payout to pay")
        self.assertContains(page, f"In payout {payout.pk}")


class QrTests(AffiliateCase):
    """A QR code drawn by the portal itself (qr.py), and a link's code as a
    picture beside the link."""

    @staticmethod
    def print_of(modules) -> str:
        return hashlib.sha256("".join("1" if cell else "0" for row in modules for cell in row).encode()).hexdigest()

    def test_the_code_is_the_one_every_reader_knows(self):
        # Compared module for module with a second generator, for every mask, version 1 to 40 and all four
        # levels, and read back by a decoder, when qr.py was written; these two are from that run.
        shop = qr.encode("https://store.ultraos.eu/r/anna/", "M")
        self.assertEqual((len(shop), self.print_of(shop)), (29, "157c09e7a753563ef18bac49cf635001a64be8cc7ab926fac2e08d30d257418a"))
        product = qr.encode("https://store.ultraos.eu/r/anna/org.acme.paid/?s=newsletter", "Q")
        self.assertEqual((len(product), self.print_of(product)), (37, "8b39f05284262677eb326159f5e3a51512b749a8b4db4ee3fa6c6ad861fba148"))

    def test_what_every_code_has(self):
        for text, level in (("", "L"), ("a", "H"), ("x" * 300, "M"), ("Grüße, 世界", "Q"), ("y" * 1500, "L")):
            modules = qr.encode(text, level)
            size = len(modules)
            self.assertEqual(((size - 17) % 4, {len(row) for row in modules}), (0, {size}))
            for x, y in ((0, 0), (size - 7, 0), (0, size - 7)):                  # the three finders: dark ring, light ring, dark core
                self.assertEqual([modules[y + 3][x + i] for i in range(7)], [True, False, True, True, True, False, True])
                self.assertEqual([modules[y][x + i] for i in range(7)], [True] * 7)
            self.assertEqual([modules[6][i] for i in range(8, size - 8)], [i % 2 == 0 for i in range(8, size - 8)])   # the timing pattern
            self.assertTrue(modules[size - 8][8])                                # the module that is always dark
        self.assertEqual(len(qr.encode("x" * qr.capacity("L"), "L")), 177)        # version 40, the largest there is
        with self.assertRaises(qr.TooLong):
            qr.encode("x" * (qr.capacity("L") + 1), "L")
        with self.assertRaises(ValueError):
            qr.encode("a", "X")
        self.assertNotEqual(qr.encode("a", "M", mask=0), qr.encode("a", "M", mask=1))
        self.assertIn(qr.encode("a", "M"), [qr.encode("a", "M", mask=mask) for mask in range(8)])

    def test_the_pictures_hold_the_modules(self):
        modules = qr.encode("https://store.example/r/anna/", "Q")
        size, border = len(modules), qr.QUIET_ZONE
        drawn = qr.svg(modules, size=300, title='The link of "anna" <b>')
        self.assertIn(f'viewBox="0 0 {size + 8} {size + 8}" width="300" height="300"', drawn)
        self.assertIn("The link of &quot;anna&quot; &lt;b&gt;", drawn)
        back = [[False] * size for _ in range(size)]
        for x, y, run in re.findall(r"M(\d+),(\d+)h(\d+)v1", drawn):
            for i in range(int(run)):
                back[int(y) - border][int(x) - border + i] = True
        self.assertEqual(back, modules)
        self.assertIn('fill="#000000"', qr.svg(modules, dark="red; drop"))           # a colour is six hex digits or the default
        self.assertIn('fill="#1d4ed8"', qr.svg(modules, dark="#1D4ED8"))
        from PIL import Image
        picture = Image.open(io.BytesIO(qr.png(modules, scale=5))).convert("L")
        self.assertEqual(picture.size, ((size + 8) * 5, (size + 8) * 5))
        seen = [[picture.getpixel(((x + border) * 5 + 2, (y + border) * 5 + 2)) < 128 for x in range(size)] for y in range(size)]
        self.assertEqual(seen, modules)
        self.assertEqual(picture.getpixel((2, 2)), 255)                           # the light border

    def test_a_links_code_is_a_picture_beside_the_link(self):
        clicks = Click.objects.count()
        shop = self.client.get("/r/anna/qr.svg")
        self.assertEqual((shop.status_code, shop["Content-Type"], shop["Cache-Control"]), (200, "image/svg+xml", "public, max-age=86400"))
        self.assertIn("http://testserver/r/anna/".replace("http://testserver", services.settings.BASE_URL), shop.content.decode())
        product = self.client.get("/r/anna/org.acme.paid/qr.svg?s=news letter!")
        self.assertIn(f"{services.settings.BASE_URL}/r/anna/org.acme.paid/?s=news-letter", product.content.decode())   # the campaign, made safe
        saved = self.client.get("/r/anna/org.acme.paid/qr.png?size=1200&download=1&s=may")
        self.assertEqual((saved["Content-Type"], saved["Content-Disposition"]), ("image/png", 'attachment; filename="anna-org.acme.paid-may.png"'))
        from PIL import Image
        wide = Image.open(io.BytesIO(saved.content)).size[0]
        self.assertTrue(1000 <= wide <= 1400, wide)
        small = Image.open(io.BytesIO(self.client.get("/r/anna/qr.png?size=5").content)).size[0]
        self.assertTrue(80 <= small <= 200, small)                                # never a picture too small to read
        self.assertEqual(self.client.get("/affiliate/join/anna/qr.svg").status_code, 200)
        self.assertEqual(Click.objects.count(), clicks)                           # a picture asked for is no link followed
        for gone in ("/r/nobody/qr.svg", "/r/anna/org.acme.nothere/qr.svg", "/affiliate/join/nobody/qr.png"):
            self.assertEqual(self.client.get(gone).status_code, 404, gone)
        services.sanction(self.anna, self.operator, Sanction.BLOCK, rule="Terms 4", facts="Under review.")
        self.assertEqual(self.client.get("/r/anna/qr.svg").status_code, 404)      # a blocked affiliate's links are no links
        with override_settings(AFFILIATES=False):
            self.assertEqual(self.client.get("/r/anna/qr.svg").status_code, 404)
        self.assertEqual(self.client.get("/r/anna/").status_code, 302)            # and the link itself still goes on

    def test_the_link_maker(self):
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/links/")
        self.assertContains(page, f'value="{services.settings.BASE_URL}/r/anna/"')
        self.assertContains(page, 'src="/r/anna/qr.svg"')
        page = self.client.get("/affiliate/links/?to=org.acme.paid&s=news letter")
        self.assertContains(page, f'value="{services.settings.BASE_URL}/r/anna/org.acme.paid/?s=news-letter"')
        self.assertContains(page, 'src="/r/anna/org.acme.paid/qr.svg?s=news-letter"')
        self.assertContains(page, "/r/anna/org.acme.paid/qr.png?s=news-letter&amp;size=600&amp;download=1")
        self.assertContains(page, "<b>5 %</b>", html=True)
        self.boost("10")
        self.assertContains(self.client.get("/affiliate/links/?to=org.acme.paid"), "5 % from the store and 10 % the publisher adds")
        page = self.client.get("/affiliate/links/?to=join&s=ignored")
        self.assertContains(page, f'value="{services.settings.BASE_URL}/affiliate/join/anna/"')
        self.assertContains(page, 'src="/affiliate/join/anna/qr.svg"')
        self.assertContains(self.client.get("/affiliate/"), "Make a link and its QR code")
        self.assertContains(self.client.get("/affiliate/products/"), "/affiliate/links/?to=org.acme.paid")
        new = self.affiliate("newbie", active=False)
        self.sign_in("newbie@example.org")
        self.assertRedirects(self.client.get("/affiliate/links/"), "/affiliate/", fetch_redirect_response=False)   # links come with the active profile
        self.assertEqual(new.state, "applied")


class RestOfPhaseThreeTests(AffiliateCase):
    """What 0.13.0 added: a ban settled on the record, the self-billed
    credit note with the payout, paying through Skrill, the merchant's
    report, the affiliate's numbers, the risk score, a code's colour and
    caption, the statement as CSV, and the native store's click."""

    def two_sales_one_approved(self, profile: AffiliateProfile | None = None) -> tuple[Commission, Commission]:
        profile = profile or self.anna
        self.follow(profile.handle)
        self.buy()
        first = Commission.objects.filter(affiliate=profile).order_by("id").last()
        Commission.objects.filter(pk=first.pk).update(approve_after=timezone.localdate())
        services.approve_due()
        self.follow(profile.handle)
        self.buy()
        second = Commission.objects.filter(affiliate=profile).order_by("id").last()
        first.refresh_from_db()
        self.assertEqual((first.state, second.state), ("approved", "pending"))
        return first, second

    def test_a_ban_is_settled_on_the_record(self):
        approved, pending = self.two_sales_one_approved()
        with self.assertRaises(services.AffiliateError):
            services.settle_ban(self.anna, self.operator)                                  # not banned
        services.sanction(self.anna, self.operator, Sanction.BAN, rule="Terms 6", facts="Fraud.")
        self.assertEqual(self.money(), (D("1.00"), D("0.00"), D("1.00"), D("0.00"), D("0.00")))
        done = services.settle_ban(self.anna, self.operator)
        approved.refresh_from_db()
        pending.refresh_from_db()
        self.assertEqual((pending.state, pending.payable, approved.state), ("forfeited", D("0.00"), "approved"))
        self.assertEqual((done["forfeited"], [p.amount for p in done["payouts"]]), ({"EUR": D("1.00")}, [D("1.00")]))
        payout = done["payouts"][0]
        self.assertEqual((payout.regardless, payout.affiliate, approved.payout), (True, self.anna, payout))
        record = Sanction.objects.get(kind="ban")
        self.assertTrue(record.settled_at)
        self.assertIn("Forfeited: 1 pending commission(s) - 1.00 EUR. Paid out: 1.00 EUR (payout", record.money)
        self.assertEqual(self.money(), (D("0.00"), D("0.00"), D("0.00"), D("1.00"), D("0.00")))
        # The last payout can be paid although the affiliate is banned; the settlement is done once.
        services.mark_paid(payout, self.operator, "SEPA 9")
        self.assertEqual(self.money()[4], D("1.00"))
        with self.assertRaises(services.AffiliateError):
            services.settle_ban(self.anna, self.operator)
        self.assertEqual(AuditEntry.objects.filter(action="affiliate.settled").count(), 1)
        # Or everything is forfeited, from the operator's page.
        bert = self.affiliate("bert")
        self.two_sales_one_approved(bert)
        services.sanction(bert, self.operator, Sanction.BAN, rule="Terms 6", facts="Stolen cards.")
        self.sign_in("operator@example.org")
        page = self.client.get(f"/operator/affiliates/{bert.pk}/")
        self.assertContains(page, "Settle the ban.")
        self.client.post(f"/operator/affiliates/{bert.pk}/", {"action": "settle", "approved": "forfeit"})
        self.assertEqual(set(Commission.objects.filter(affiliate=bert).values_list("state", flat=True)), {"forfeited"})
        self.assertEqual((self.money(bert), AffiliatePayout.objects.filter(affiliate=bert).count()), ((), 0))
        self.assertIn("What was approved and owed is forfeited as well.", Sanction.objects.get(affiliate=bert, kind="ban").money)
        self.assertNotContains(self.client.get(f"/operator/affiliates/{bert.pk}/"), "Settle the ban.")
        self.sign_in("bert@example.org")
        self.assertContains(self.client.get("/affiliate/"), "Forfeited by a ban")

    def test_the_document_comes_with_the_payout(self):
        from .test_money import SELLER
        from ultrastore_portal.billing.models import Invoice, VatRate
        VatRate.objects.create(country="DE", percent=D("19"), valid_from=dt.date(2020, 1, 1))
        with override_settings(**SELLER):
            self.anna.vat_id, self.anna.legal_name = "DE 999 888 777", "Anna Example e.K."
            self.anna.save()
            self.follow()
            self.buy()
            series = f"UO-{timezone.localdate().year}"                                # one a year
            self.assertEqual(Invoice.objects.get().number, f"{series}-000001")        # the sale's invoice opens the series
            self.approve()
            payout = services.build(timezone.localdate(), self.operator, self.anna)[0]
            # 19.90 gross with 19 % in it: net 16.72, 5 % of it 0.84; the document adds 19 % on top.
            self.assertEqual((payout.amount, payout.document_no, payout.document_issued, payout.document_vat_percent, payout.document_vat, payout.gross),
                             (D("0.84"), f"{series}-000002", timezone.localdate(), D("19"), D("0.16"), D("1.00")))
            self.assertEqual(payout.document_recipient, "Anna Example e.K.\nVAT id DE 999 888 777")
            self.assertEqual(payout.document_note, "")
            self.sign_in("anna@example.org")
            page = self.client.get(f"/affiliate/payouts/{payout.pk}/document/")
            self.assertContains(page, "Self-billed credit note")
            self.assertContains(page, f"{series}-000002")
            self.assertContains(page, "ULTRA OS Project GmbH")
            self.assertContains(page, "<b>1.00 EUR</b>", html=True)
            self.assertContains(self.client.get(f"/affiliate/payouts/{payout.pk}/"), "<b>1.00 EUR</b> transferred")
            self.sign_in("operator@example.org")
            self.assertContains(self.client.get(f"/operator/affiliates/payouts/{payout.pk}/"), "<b>1.00 EUR</b> (0.84 plus 19 % VAT, 0.16)")
            # Another EU country: reverse charge. No VAT id: no VAT shown, and the note says why.
            bert, carl = self.affiliate("bert"), self.affiliate("carl")
            bert.vat_id = "FR12345678901"
            bert.save()
            for profile in (bert, carl):
                self.follow(profile.handle)
                self.buy()
            self.approve()
            for profile in (bert, carl):
                made = services.build(timezone.localdate(), self.operator, profile)[0]
                self.assertEqual((made.document_vat, made.gross), (D("0.00"), D("0.84")))
                self.assertIn("Reverse charge" if profile is bert else "no VAT id", made.document_note)
            self.assertEqual([p.document_no for p in AffiliatePayout.objects.order_by("id")], [f"{series}-000002", f"{series}-000005", f"{series}-000006"])
        # Without the seller's details there is no document, and the pages say so.
        self.follow()
        self.buy()
        self.approve()
        plain = services.build(timezone.localdate(), self.operator, self.anna)[0]
        self.assertEqual((plain.document_no, plain.gross), ("", plain.amount))
        self.sign_in("anna@example.org")
        self.assertEqual(self.client.get(f"/affiliate/payouts/{plain.pk}/document/").status_code, 404)
        self.assertEqual(documents.vat_country("EL123"), "EL")
        self.assertEqual(documents.vat_country("XX123"), "")

    def test_the_statement_is_also_a_csv_file(self):
        self.follow()
        self.buy()
        self.approve()
        payout = self.pay()[0]
        self.sign_in("anna@example.org")
        saved = self.client.get(f"/affiliate/payouts/{payout.pk}/csv/")
        self.assertEqual((saved.status_code, saved["Content-Type"], saved["Content-Disposition"]),
                         (200, "text/csv; charset=utf-8", f'attachment; filename="affiliate-payout-{payout.pk}.csv"'))
        rows = saved.content.decode().splitlines()
        self.assertEqual(rows[0], "date,product,for,campaign,reckoned_on,rate_percent,commission,held_back,in_this_payout,currency")
        self.assertIn(f"{timezone.localdate().isoformat()},Paid,link,,19.90,5,1.00,0.00,1.00,EUR", rows)
        self.assertIn("payout,1.00,EUR", rows)
        self.sign_in("operator@example.org")
        self.assertEqual(self.client.get(f"/operator/affiliates/payouts/{payout.pk}/?format=csv")["Content-Type"], "text/csv; charset=utf-8")

    def test_a_payout_is_paid_through_skrill(self):
        from unittest import mock
        from ultrastore_portal.billing.providers import skrill
        calls = []
        def fake(url, fields):
            calls.append((url, fields))
            if fields.get("action") == "prepare":
                return "<response><sid>sid-77</sid></response>"
            return ("<response><transaction><amount>1.00</amount><currency>EUR</currency><id>555123</id><status>2</status>"
                    "<status_msg>processed</status_msg></transaction></response>")
        api = skrill.SkrillApi("https://www.skrill.com/app", "shop@ultraos.eu", "the api password", call=fake)
        self.anna.skrill_email = "anna@skrill.example"
        self.anna.save()
        self.follow()
        self.buy()
        self.approve()
        payout = services.build(timezone.localdate(), self.operator, self.anna)[0]
        self.assertEqual(payout.skrill_email, "anna@skrill.example")
        paid = services.pay_through_skrill(payout, self.operator, api)
        self.assertEqual((paid.state, paid.reference, paid.note), ("paid", "Skrill 555123", "Paid through Skrill to anna@skrill.example"))
        prepare, transfer = calls
        self.assertEqual((prepare[0], prepare[1]["action"], prepare[1]["bnf_email"], prepare[1]["amount"], prepare[1]["currency"], prepare[1]["frn_trn_id"]),
                         ("https://www.skrill.com/app/pay.pl", "prepare", "anna@skrill.example", "1.00", "EUR", f"affiliate-payout-{payout.pk}"))
        self.assertEqual(prepare[1]["password"], hashlib.md5(b"the api password").hexdigest())
        self.assertEqual(transfer[1], {"action": "transfer", "sid": "sid-77"})
        with self.assertRaises(services.AffiliateError):
            services.pay_through_skrill(paid, self.operator, api)                             # paid already
        # Skrill refusing leaves the payout open.
        self.follow()
        self.buy()
        self.approve()
        again = services.build(timezone.localdate(), self.operator, self.anna)[0]
        def refusing(url, fields):
            return "<response><error><error_msg>BALANCE_NOT_ENOUGH</error_msg></error></response>"
        with self.assertRaises(services.AffiliateError) as refused:
            services.pay_through_skrill(again, self.operator, skrill.SkrillApi("https://www.skrill.com/app", "shop@ultraos.eu", "pw", call=refusing))
        self.assertIn("BALANCE_NOT_ENOUGH", str(refused.exception))
        again.refresh_from_db()
        self.assertEqual(again.state, "open")
        # The operator's page offers it only with Skrill configured, and pays from there.
        self.sign_in("operator@example.org")
        self.assertNotContains(self.client.get(f"/operator/affiliates/payouts/{again.pk}/"), "Pay through Skrill")
        with override_settings(PAYMENT_PROVIDER="skrill", SKRILL_PAY_TO_EMAIL="shop@ultraos.eu", SKRILL_API_PASSWORD="the api password"):
            self.assertContains(self.client.get(f"/operator/affiliates/payouts/{again.pk}/"), "Pay through Skrill")
            with mock.patch.object(services, "skrill_api", return_value=api):
                self.client.post(f"/operator/affiliates/payouts/{again.pk}/", {"action": "skrill"})
        again.refresh_from_db()
        self.assertEqual((again.state, again.reference), ("paid", "Skrill 555123"))
        # A profile without a Skrill address is paid by transfer, as before.
        self.anna.skrill_email = ""
        self.anna.save()
        with self.assertRaises(services.AffiliateError):
            services.pay_through_skrill(AffiliatePayout.objects.create(affiliate=self.anna, currency="EUR", amount=D("5.00")), self.operator, api)

    def test_a_merchant_reports_an_affiliate(self):
        self.sign_in("dev@example.org")
        page = self.client.post("/console/affiliates/", {"report": "1", "report-handle": "nobody", "report-what": "x"})
        self.assertContains(page, "No affiliate of that name.")
        self.client.post("/console/affiliates/", {"report": "1", "report-handle": "ANNA", "report-what": "Bids on our name in search advertising.",
                                                  "report-evidence": "Seen on 3 May, screenshot kept."})
        row = AffiliateReport.objects.get()
        self.assertEqual((row.publisher, row.affiliate, row.state, row.reported_by.email), (self.publisher, self.anna, "open", "dev@example.org"))
        self.assertContains(self.client.get("/console/affiliates/"), "Bids on our name in search advertising.")
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/affiliates/")
        self.assertContains(page, "Reports from merchants")
        self.assertContains(page, "Seen on 3 May, screenshot kept.")
        self.assertContains(self.client.get(f"/operator/affiliates/{self.anna.pk}/"), "Bids on our name")
        self.client.post("/operator/affiliates/", {"action": "close_report", "report": row.pk, "outcome": ""})
        self.assertEqual(AffiliateReport.objects.get().state, "open")                       # an outcome is said
        self.client.post("/operator/affiliates/", {"action": "close_report", "report": row.pk, "outcome": "Blocked for 30 days; the ads are gone."})
        row.refresh_from_db()
        self.assertEqual((row.state, row.closed_by, bool(row.closed_at)), ("closed", self.operator, True))
        self.assertNotContains(self.client.get("/operator/affiliates/"), "Reports from merchants")
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/affiliates/"), "Blocked for 30 days; the ads are gone.")
        self.assertEqual(AuditEntry.objects.filter(action__in=["affiliate.reported", "affiliate.report_closed"]).count(), 2)

    def test_the_affiliates_numbers_by_period_campaign_and_product(self):
        self.client.get("/r/anna/org.acme.paid/?s=newsletter")
        self.buy()
        self.client.get("/r/anna/org.acme.paid/?s=newsletter")
        self.client.get("/r/anna/?s=poster")
        ClickDay.objects.create(affiliate=self.anna, day=timezone.localdate() - dt.timedelta(days=60), label="poster", clicks=40)
        numbers = stats.dashboard(self.anna, 30)
        self.assertEqual((numbers["days"], numbers["clicks"], numbers["sales"], numbers["customers"], numbers["earned"]),
                         (30, 3, 1, 0, [{"currency": "EUR", "amount": D("1.00")}]))
        self.assertEqual([(c["label"], c["clicks"], c["sales"], c["rate"]) for c in numbers["campaigns"]], [("newsletter", 2, 1, "50.0"), ("poster", 1, 0, "0.0")])
        self.assertEqual([(p["product"], p["sales"]) for p in numbers["products"]], [("Paid", 1)])
        self.assertEqual(stats.dashboard(self.anna, 90)["clicks"], 43)                      # the counted days are in
        self.assertEqual(stats.dashboard(self.anna, 999)["days"], 30)                       # not a period: the default
        chart = numbers["chart"][0]
        self.assertEqual((chart["currency"], len(chart["weeks"]), chart["weeks"][-1]["links"], chart["weeks"][-1]["height"], chart["top"]),
                         ("EUR", 12, D("1.00"), 100, D("1.00")))
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/?days=7")
        self.assertContains(page, "Your numbers")
        self.assertContains(page, '<a class="nav-link active" href="?days=7">7 days</a>', html=True)
        self.assertContains(page, "newsletter")
        self.assertContains(page, "By week, EUR")

    def test_the_risk_score_marks_what_the_operator_should_look_at(self):
        self.assertEqual(stats.risk(self.anna), (0, []))
        # A flood of clicks and nothing sold.
        ClickDay.objects.create(affiliate=self.anna, day=timezone.localdate() - dt.timedelta(days=2), clicks=400)
        ClickDay.objects.create(affiliate=self.anna, day=timezone.localdate() - dt.timedelta(days=1), clicks=200)
        score, notes = stats.risk(self.anna)
        self.assertEqual((score, notes), (2, ["600 clicks in seven days and no sale in thirty."]))
        # Three sales, two given back: most of the money.
        for _ in range(3):
            self.follow()
            self.buy()
        for n, order in enumerate(Order.objects.order_by("id")[:2]):
            self.answers += ["<response><sid>s1</sid></response>", f"<response><mb_transaction_id>90030{n}</mb_transaction_id><status>2</status></response>"]
            billing.refund(order, self.operator)
        bert = self.affiliate("bert")
        score, notes = stats.risk(self.anna)
        self.assertEqual(score, 3)                                                         # the flood no longer counts: there were sales
        self.assertIn("2.00 of 3.00 earned in ninety days was given back (66 %).", notes)
        self.assertIn("3 sales to the same payer's address.", notes)
        self.assertEqual(services.maintain()["scored"], 2)
        self.anna.refresh_from_db()
        bert.refresh_from_db()
        self.assertEqual((self.anna.risk_score, self.anna.flagged, bert.risk_score, bert.flagged, bool(self.anna.risk_checked)), (3, True, 0, False, True))
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/affiliates/?state=flagged")
        self.assertContains(page, '<span class="badge text-bg-danger">3</span>', html=True)
        self.assertNotContains(page, "bert")
        self.assertContains(self.client.get(f"/operator/affiliates/{self.anna.pk}/"), "3 sales to the same payer")
        # A burst against the month's median, and sign-ups at one domain in a day.
        for day in range(1, 11):
            ClickDay.objects.create(affiliate=bert, day=timezone.localdate() - dt.timedelta(days=day), clicks=10 if day > 1 else 90)
        self.assertEqual(stats.risk(bert), (1, [f"A burst of 90 clicks on {(timezone.localdate() - dt.timedelta(days=1)).isoformat()} against a median of 10 a day."]))
        for n in range(3):
            customer = User.objects.create_user(f"c{n}@farm.example", PASSWORD, email_verified=True)
            Binding.objects.create(customer=customer, affiliate=bert, through="signup")
        self.assertEqual(stats.risk(bert)[0], 3)
        self.assertIn("3 customers signed up at @farm.example on", stats.risk(bert)[1][-1])

    def test_a_codes_colour_and_caption(self):
        teal = self.client.get("/r/anna/qr.svg?color=0f766e&caption=Scan%20to%20buy%20%3Cnow%3E").content.decode()
        self.assertIn('fill="#0f766e"', teal)
        self.assertIn(">Scan to buy &lt;now&gt;</text>", teal)
        self.assertNotIn('fill="#000000"', teal)
        white = self.client.get("/r/anna/qr.svg?color=ffffff").content.decode()
        self.assertIn('fill="#000000"', white)                                                # a light colour would not scan
        from PIL import Image
        plain = Image.open(io.BytesIO(self.client.get("/r/anna/qr.png?size=300").content))
        captioned = Image.open(io.BytesIO(self.client.get("/r/anna/qr.png?size=300&caption=Scan%20me&color=1d4ed8").content))
        self.assertEqual(plain.size[0], captioned.size[0])
        self.assertGreater(captioned.size[1], plain.size[1])                                  # the band under the code
        band = captioned.convert("RGB")
        self.assertIn((29, 78, 216), {band.getpixel((x, y)) for x in range(0, band.size[0], 2) for y in range(plain.size[1], band.size[1], 2)})   # drawn in blue
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/links/?to=org.acme.paid&s=may&color=0f766e&caption=Scan+to+buy")
        self.assertContains(page, 'src="/r/anna/org.acme.paid/qr.svg?s=may&amp;color=0f766e&amp;caption=Scan+to+buy"')
        self.assertContains(page, '<option value="0f766e" selected>Teal</option>', html=True)
        self.assertContains(self.client.get("/affiliate/links/?color=ffffff"), 'src="/r/anna/qr.svg"')   # nothing to carry

    def test_the_native_store_records_a_click_and_sends_it_with_the_checkout(self):
        answer = self.client.post("/v1/affiliates/click", {"handle": "anna", "app": "org.acme.paid", "s": "poster"}, content_type="application/json")
        self.assertEqual(answer.status_code, 200)
        body = answer.json()
        click = Click.objects.get()
        self.assertEqual((body["token"], body["handle"], body["app"], body["days"], click.label), (click.token, "anna", "org.acme.paid", 90, "poster"))
        self.assertEqual(self.client.post("/v1/affiliates/click", {"handle": "nobody"}, content_type="application/json").status_code, 404)
        self.assertEqual(self.client.post("/v1/affiliates/click", {"handle": "anna", "app": "org.acme.nothere"}, content_type="application/json").status_code, 404)
        self.assertEqual(self.client.post("/v1/affiliates/click", {}, content_type="application/json").status_code, 400)
        self.assertEqual(self.client.post("/v1/affiliates/click", "nonsense", content_type="application/json").status_code, 400)
        self.assertEqual(Click.objects.count(), 1)
        with override_settings(AFFILIATES=False):
            self.assertEqual(self.client.post("/v1/affiliates/click", {"handle": "anna"}, content_type="application/json").status_code, 404)
        # The store's checkout carries it as ref and via, like the web buy page.
        order = self.client.post("/v1/checkout", {"app": "org.acme.paid", "ref": body["token"], "via": body["token"]}, content_type="application/json").json()
        self.client.post(f"/pay/{order['order_id']}/test/", {"outcome": "paid"})
        line = Commission.objects.get()
        self.assertEqual((line.affiliate, line.basis, line.label, line.amount), (self.anna, "product_link", "poster", D("1.00")))
        shop = self.client.post("/v1/affiliates/click", {"handle": "anna"}, content_type="application/json").json()
        self.assertEqual((shop["app"], Click.objects.filter(app__isnull=True).count()), ("", 1))


class OwnProductsTests(BindingCase):
    """The project's own products: 30 % for the software, 10 % for the
    hardware, on every sale - the base from the store's fee, the rest from
    the project's own proceeds."""

    def setUp(self):
        super().setUp()
        override = override_settings(AFFILIATE_OWN_PUBLISHERS=[self.publisher.slug])
        override.enable()
        self.addCleanup(override.disable)

    def goods(self, app_id: str = "org.acme.laptop", *, publisher=None, price: str = "1000.00", delivery: str = "0"):
        from ultrastore_portal.shops.models import Product
        from ultrastore_portal.store.models import App

        app = App.objects.create(app_id=app_id, publisher=publisher or self.publisher, kind="goods", name="Laptop", summary="A laptop", description="A laptop.",
                                 pricing_model="one-time", price=D(price), currency="EUR", visibility="listed")
        Product.objects.create(app=app, shop="market", genre="computers", stock=5, delivery_price=D(delivery), published_at=timezone.now())
        return app

    def parts(self, payment: Payment) -> tuple:
        line = Commission.objects.filter(payment=payment).exclude(basis="super").get()
        return line.basis, line.net, line.base_percent, line.boost_percent, line.operator_part, line.merchant_part, line.amount

    def test_software_earns_thirty_percent_and_the_rest_of_it_is_the_projects_own(self):
        self.assertEqual(services.percent_for(self.other), (D("5"), D("25")))
        payment = self.purchase(None, self.other, ref=self.anna)   # 10.00
        self.assertEqual(self.parts(payment), ("product_link", D("10.00"), D("5"), D("25"), D("0.50"), D("2.50"), D("3.00")))
        self.assertEqual((payment.store_fee, payment.boost_amount, payment.publisher_share), (D("1.50"), D("2.50"), D("6.00")))

    def test_hardware_earns_ten_percent(self):
        laptop = self.goods()
        self.assertEqual(services.percent_for(laptop), (D("5"), D("5")))
        self.assertEqual(self.parts(self.purchase(None, laptop, ref=self.anna))[-1], D("100.00"))

    def test_other_products_earn_the_base(self):
        bolt = self.make_publisher("bolt@example.org", "bolt")
        chair = self.goods("org.bolt.chair", publisher=bolt)
        self.assertEqual(services.percent_for(chair), (D("5"), D("0")))
        self.assertEqual(self.parts(self.purchase(None, chair, ref=self.anna))[-1], D("50.00"))

    def test_a_bound_customers_purchase_earns_the_same_rate(self):
        payment = self.purchase(self.carl, self.other, via=self.anna)
        self.assertEqual(self.parts(payment)[0], "bound_customer")
        self.assertEqual(self.parts(payment)[-1], D("3.00"))

    def test_a_boost_that_comes_to_more_counts_and_one_that_comes_to_less_does_not(self):
        self.boost("10", app=self.other)
        self.assertEqual(services.percent_for(self.other), (D("5"), D("25")))
        self.boost("40", app=self.other)
        self.assertEqual(services.percent_for(self.other), (D("5"), D("40")))

    def test_the_delivery_earns_nothing(self):
        laptop = self.goods(price="100.00", delivery="20.00")
        self.client.get(f"/r/anna/{laptop.app_id}/")
        self.client.post("/basket/add/", {"product": laptop.app_id, "quantity": 2})
        self.client.post("/basket/checkout/", {"email": "buyer@example.org", "name": "Buyer", "street": "Way 1", "postcode": "10115", "city": "Berlin", "country": "DE"})
        order = Order.objects.get(app=laptop)
        self.assertEqual((order.amount, order.delivery_charge), (D("220.00"), D("20.00")))
        self.client.post(f"/pay/{order.checkout.public_id}/test/", {"outcome": "paid"})
        payment = Payment.objects.get(order=order, kind="sale")
        self.assertEqual(self.parts(payment), ("product_link", D("200.00"), D("5"), D("5"), D("10.00"), D("10.00"), D("20.00")))

    def test_a_basket_credits_each_line_to_its_own_link(self):
        laptop, screen = self.goods(price="100.00"), self.goods("org.acme.screen", price="50.00")
        self.client.get(f"/r/anna/{laptop.app_id}/")
        self.client.get(f"/r/bert/{screen.app_id}/")
        for app in (laptop, screen):
            self.client.post("/basket/add/", {"product": app.app_id, "quantity": 1})
        self.client.post("/basket/checkout/", {"email": "buyer@example.org", "name": "Buyer", "street": "Way 1", "postcode": "10115", "city": "Berlin", "country": "DE"})
        checkout = Order.objects.get(app=laptop).checkout
        self.client.post(f"/pay/{checkout.public_id}/test/", {"outcome": "paid"})
        self.assertEqual(sorted(Commission.objects.values_list("affiliate__handle", "amount")), [("anna", D("10.00")), ("bert", D("5.00"))])

    # ----- the days of hardware count from its delivery

    def laptop_bought(self, days_ago: int = 0):
        """Bought in the basket through anna's link: the order's delivery and
        anna's commission."""
        laptop = self.goods()
        self.client.get(f"/r/anna/{laptop.app_id}/")
        self.client.post("/basket/add/", {"product": laptop.app_id, "quantity": 1})
        self.client.post("/basket/checkout/", {"email": "buyer@example.org", "name": "Buyer", "street": "Way 1", "postcode": "10115", "city": "Berlin", "country": "DE"})
        order = Order.objects.get(app=laptop)
        self.client.post(f"/pay/{order.checkout.public_id}/test/", {"outcome": "paid"})
        line = Commission.objects.get(order=order, affiliate=self.anna)
        if days_ago:
            Payment.objects.filter(order=order).update(at=timezone.now() - dt.timedelta(days=days_ago))
        return order.delivery, line

    def console(self, delivery, action: str, **data):
        self.sign_in("dev@example.org")
        return self.client.post(f"/console/deliveries/{delivery.pk}/{action}/", data, follow=True)

    def waits(self, line) -> tuple:
        """In days from today until the line may be approved - None while
        that is not known - and whether it waits for the delivery."""
        line = Commission.objects.get(pk=line.pk)
        return (line.approve_after - timezone.localdate()).days if line.approve_after else None, line.awaits_delivery

    def test_hardware_that_comes_late_is_approved_thirty_days_after_it_came(self):
        delivery, line = self.laptop_bought(days_ago=25)
        self.assertEqual(self.waits(line), (None, True))                           # not sent yet: the days have not begun
        self.console(delivery, "ship", carrier="DHL")
        self.assertEqual(self.waits(line), (60, True))                             # 30 days to come and 30 to go back
        self.console(delivery, "delivered")
        self.assertEqual(self.waits(line), (30, False))
        today = timezone.localdate()
        self.assertEqual(services.approve_due(today + dt.timedelta(days=29)), 0)   # 54 days after the payment
        self.assertEqual(services.approve_due(today + dt.timedelta(days=30)), 1)

    def test_a_superaffiliates_share_waits_for_the_parcel_too(self):
        self.anna.superaffiliate = self.bert
        self.anna.save()
        delivery, line = self.laptop_bought()
        share = Commission.objects.get(order=delivery.order, affiliate=self.bert)
        self.assertEqual((self.waits(line), self.waits(share)), ((None, True), (None, True)))
        self.console(delivery, "delivered")
        self.assertEqual((self.waits(line), self.waits(share)), ((30, False), (30, False)))

    def test_a_parcel_that_is_not_marked_sent_earns_nothing_yet(self):
        delivery, line = self.laptop_bought(days_ago=200)
        Commission.objects.filter(pk=line.pk).update(approve_after=timezone.localdate())   # a day from before the rule
        self.assertEqual(services.approve_due(), 0)
        self.assertEqual(self.waits(line), (None, True))
        self.assertEqual(services.approve_due(timezone.localdate() + dt.timedelta(days=400)), 0)

    def test_a_sale_that_is_refunded_before_it_was_sent_is_settled(self):
        delivery, line = self.laptop_bought()
        billing.refund(delivery.order, None)
        self.assertEqual(self.waits(line), (0, False))
        self.assertEqual(services.approve_due(), 1)
        self.assertEqual((services.sums(self.anna)[0]["pending"], services.sums(self.anna)[0]["balance"]), (D("0"), D("0")))

    def test_a_parcel_nobody_marks_delivered_keeps_no_commission_for_ever(self):
        delivery, line = self.laptop_bought()
        self.console(delivery, "ship")
        self.assertEqual(self.waits(line), (60, True))
        today = timezone.localdate()
        self.assertEqual(services.approve_due(today + dt.timedelta(days=59)), 0)
        self.assertEqual(services.approve_due(today + dt.timedelta(days=60)), 1)
        type(delivery).objects.filter(pk=delivery.pk).update(shipped_at=timezone.now() - dt.timedelta(days=30))
        Commission.objects.filter(pk=line.pk).update(state="pending")
        self.assertFalse(Commission.objects.get(pk=line.pk).awaits_delivery)       # by now it counts as delivered
        Commission.objects.filter(pk=line.pk).update(state="approved")
        self.console(delivery, "delivered")                                        # approved is approved
        self.assertEqual(Commission.objects.get(pk=line.pk).state, "approved")

    def test_a_parcel_is_sent_and_delivered_once(self):
        delivery, line = self.laptop_bought()
        self.console(delivery, "delivered")
        first = type(delivery).objects.get(pk=delivery.pk).delivered_at
        self.assertContains(self.console(delivery, "delivered"), "marked delivered already")
        self.assertContains(self.console(delivery, "ship"), "was sent already")
        delivery.refresh_from_db()
        self.assertEqual((delivery.state, delivery.delivered_at), ("delivered", first))
        self.assertEqual(self.waits(line), (30, False))

    def test_a_return_that_is_asked_for_has_its_time_before_the_commission_is_approved(self):
        delivery, line = self.laptop_bought(days_ago=20)
        self.console(delivery, "delivered")
        type(delivery).objects.filter(pk=delivery.pk).update(delivered_at=timezone.now() - dt.timedelta(days=13))
        self.client.logout()
        self.client.post(f"/orders/{delivery.order.public_id}/return/?secret={delivery.order.secret}", {"reason": "Too loud."})
        self.assertEqual(self.waits(line), (30, False))                            # not in 17 days, when the parcel is on its way back
        self.console(delivery, "returned")
        self.assertEqual(Commission.objects.filter(order=delivery.order).aggregate(sum=Sum("amount"))["sum"], D("0"))
        services.approve_due(timezone.localdate() + dt.timedelta(days=30))
        self.assertEqual(services.sums(self.anna, timezone.localdate() + dt.timedelta(days=30))[0]["balance"], D("0"))

    def test_a_line_from_before_that_counts_from_the_payment_is_reckoned_again(self):
        delivery, line = self.laptop_bought(days_ago=30)
        self.console(delivery, "delivered")
        Commission.objects.filter(pk=line.pk).update(approve_after=timezone.localdate())
        self.assertEqual(services.approve_due(), 0)
        self.assertEqual(self.waits(line), (30, False))

    def test_software_and_another_sellers_goods(self):
        self.assertEqual(self.waits(Commission.objects.get(payment=self.purchase(None, self.other, ref=self.anna))), (30, False))
        bolt = self.make_publisher("bolt@example.org", "bolt")
        chair = self.goods("org.bolt.chair", publisher=bolt)
        self.assertEqual(self.waits(Commission.objects.get(payment=self.purchase(None, chair, ref=self.anna))), (None, True))   # goods are goods, whoever sells them

    def test_the_affiliate_reads_what_a_commission_waits_for(self):
        delivery, _ = self.laptop_bought()
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/")
        self.assertContains(page, "Pending, waiting for delivery")
        self.assertContains(page, "For hardware the 30 days count from its delivery, once the seller has sent it; if the delivery is never reported, from 30 days after the parcel was sent.")
        self.console(delivery, "delivered")
        self.sign_in("anna@example.org")
        page = self.client.get("/affiliate/")
        day = timezone.localdate() + dt.timedelta(days=30)
        self.assertContains(page, f"Pending until {day.day} {day:%b}")
        self.assertNotContains(page, "waiting for delivery")

    def test_the_affiliates_find_the_shops_products_with_what_they_pay(self):
        from ultrastore_portal.affiliates import links

        self.goods()
        found = {row["app"].app_id: row["total"] for row in links.products()}
        self.assertEqual((found["org.acme.laptop"], found["org.acme.notes"]), ("10", "30"))
        self.assertEqual(links.own_rates(), {"software": "30", "hardware": "10"})
        with override_settings(AFFILIATE_OWN_PUBLISHERS=[]):
            self.assertEqual(links.own_rates(), {})
            self.assertEqual(services.percent_for(self.other), (D("5"), D("0")))
