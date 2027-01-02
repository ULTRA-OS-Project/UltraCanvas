"""Where the money goes was changed (billing/paid_to.py): the owner is
mailed, no payout is made for some days, and the one that was due in them
is made up afterwards - for a publisher and for an affiliate alike."""

from __future__ import annotations

import datetime as dt
import io
from decimal import Decimal
from unittest import mock

from django.core import mail
from django.core.management import call_command
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.accounts.models import User
from ultrastore_portal.affiliates import services
from ultrastore_portal.affiliates.models import AffiliatePayout, AffiliateProfile, Commission
from ultrastore_portal.billing import payouts
from ultrastore_portal.billing.models import Payment, Payout
from ultrastore_portal.store.models import AuditEntry, Publisher, PublisherMember

from .test_affiliates import AffiliateCase
from .test_billing import BillingCase
from .test_portal import PASSWORD

D = Decimal
OWN, OTHER = "Acme Ltd\nDE89 3704 0044 0532 0130 00", "Mallory\nGB29 NWBK 6016 1331 9268 19"


def changed_days_ago(payee, days: int) -> None:
    type(payee).objects.filter(pk=payee.pk).update(paid_to_changed=timezone.now() - dt.timedelta(days=days))
    payee.refresh_from_db()


@override_settings(PAYOUT_HOLD_DAYS=0)
class PublisherTests(BillingCase):
    def setUp(self):
        super().setUp()
        self.today = timezone.localdate()
        Publisher.objects.filter(pk=self.publisher.pk).update(payout_details=OWN)
        self.publisher.refresh_from_db()

    def sale(self) -> Payment:
        order = self.checkout()
        self.client.post(f"/pay/{order['order_id']}/test/", {"outcome": "paid"})
        return Payment.objects.filter(order__public_id=order["order_id"]).get()

    def change(self, email: str = "dev@example.org", **fields) -> list:
        """The profile saved on its page, and the mails that sent."""
        self.sign_in(email)
        mail.outbox.clear()
        with self.captureOnCommitCallbacks(execute=True):
            self.client.post("/console/publisher/", {"name": "Acme", "website": "", "support_email": "dev@example.org", "description": "",
                                                     "legal_name": "Acme Ltd", "vat_id": "", "payout_details": OWN, **fields})
        self.publisher.refresh_from_db()
        return [m for m in mail.outbox if "for payouts changed" in m.subject]

    def test_the_owner_is_mailed_and_nobody_the_page_could_name(self):
        helper = User.objects.create_user("helper@example.org", PASSWORD, name="Hal", email_verified=True)
        PublisherMember.objects.create(publisher=self.publisher, user=helper, role=PublisherMember.BILLING)
        sent, = self.change(payout_details=OTHER, support_email="mallory@example.net")   # the support address is on the same page
        self.assertEqual((sent.to, sent.subject), (["dev@example.org"], "UltraStore: your bank details for payouts changed"))
        self.assertIn("where the store pays Acme's share of its sales was changed on", sent.body)
        self.assertIn("before: Acme Ltd, DE** **** **** **** **30 00", sent.body)
        self.assertIn("now:    Mallory, GB** NWBK **** **** **68 19", sent.body)
        self.assertNotIn("3704", sent.body)
        first = self.today + dt.timedelta(days=7)
        self.assertEqual(self.publisher.payouts_from, first)
        self.assertEqual(sent.body.count(f"{first.day} {first:%B %Y}"), 2)               # to the owner, and to one who was broken into
        self.assertRegex(sent.body, r"https?://\S+/account/password/reset/")
        self.assertRegex(sent.body, r"https?://\S+/console/publisher/")
        entry = AuditEntry.objects.get(action="publisher.paid_to")
        self.assertEqual((entry.target, entry.detail, entry.actor.email), ("acme", {"changed": ["bank details"]}, "dev@example.org"))

    def test_what_does_not_move_the_money_neither_mails_nor_waits(self):
        self.assertEqual(self.change(website="https://acme.example", payout_details=OWN.replace("\n", "\r\n").replace(" ", "  ")), [])
        self.assertEqual((self.publisher.website, self.publisher.paid_to_changed), ("https://acme.example", None))
        helper = User.objects.create_user("helper@example.org", PASSWORD, name="Hal", email_verified=True)
        PublisherMember.objects.create(publisher=self.publisher, user=helper, role=PublisherMember.DEVELOPER)
        self.assertEqual(self.change("helper@example.org", payout_details=OTHER, website=""), [])
        self.assertEqual((self.publisher.website, self.publisher.payouts_from), ("", None))
        self.assertFalse(AuditEntry.objects.filter(action="publisher.paid_to").exists())

    def test_the_payout_waits_and_is_made_up(self):
        self.sale()
        self.change(payout_details=OTHER)
        self.assertContains(self.client.get("/console/publisher/"), "no payout is made before")
        self.assertContains(self.client.get("/console/sales/"), "no payout is made before")
        self.sign_in("operator@example.org")
        page = self.client.post("/operator/payouts/", {"until": self.today.isoformat()}, follow=True)
        self.assertContains(page, "0 payout(s) made")
        self.assertContains(page, "<h2>Waiting</h2>")
        self.assertEqual((Payout.objects.count(), payouts.make_up()), (0, []))           # and the daily maintenance leaves it as well
        self.change(payout_details=OWN)                                                  # the owner puts it back: that waits in its turn
        changed_days_ago(self.publisher, 6)
        self.assertEqual((payouts.build(self.today), payouts.make_up()), ([], []))
        changed_days_ago(self.publisher, 7)
        out = io.StringIO()
        call_command("money", "maintain", stdout=out)
        self.assertIn("1 payout(s) made up", out.getvalue())
        payout = Payout.objects.get()
        self.assertEqual((payout.amount, payout.until, payout.details), (D("16.91"), self.today, OWN))
        self.publisher.refresh_from_db()
        self.assertEqual((self.publisher.payout_waits, payouts.make_up()), (None, []))
        self.sign_in("operator@example.org")
        self.assertNotContains(self.client.get("/operator/payouts/"), "<h2>Waiting</h2>")

    def test_only_who_changed_it_waits(self):
        self.sale()
        self.make_publisher("other@example.org", "other")
        other = Publisher.objects.get(slug="other")
        Publisher.objects.filter(pk=other.pk).update(paid_to_changed=timezone.now())
        self.assertEqual([p.publisher for p in payouts.build(self.today)], [self.publisher])
        other.refresh_from_db()
        self.assertIsNone(other.payout_waits)                                            # nothing was due to it: nothing waits

    def test_a_payout_made_before_is_paid_where_it_was_made_for(self):
        self.sale()
        payout, = payouts.build(self.today)
        self.change(payout_details=OTHER)
        self.sign_in("operator@example.org")
        page = self.client.get(f"/operator/payouts/{payout.pk}/")
        self.assertContains(page, "DE89 3704 0044 0532 0130 00")
        self.assertNotContains(page, "Mallory")
        self.assertEqual(payouts.mark_paid(payout, self.operator, "SEPA 1").state, "paid")

    def test_a_payout_made_without_details_is_no_way_around_it(self):
        Publisher.objects.filter(pk=self.publisher.pk).update(payout_details="")
        self.sale()
        payout, = payouts.build(self.today)
        self.change(payout_details=OTHER)
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get(f"/operator/payouts/{payout.pk}/"), "pay nothing there before")
        with self.assertRaisesMessage(payouts.PayoutError, "nothing is paid there before"):
            payouts.mark_paid(payout, self.operator, "SEPA 1")
        changed_days_ago(self.publisher, 7)
        self.assertEqual(payouts.mark_paid(payout, self.operator, "SEPA 1").state, "paid")

    def test_the_admin_site_is_no_way_around_it(self):
        self.operator.is_superuser = True
        self.operator.save()
        self.sign_in("operator@example.org")
        page = self.client.get(f"/admin/store/publisher/{self.publisher.pk}/change/")
        self.assertEqual(page.status_code, 200)
        member = self.publisher.members.get()
        mail.outbox.clear()
        with self.captureOnCommitCallbacks(execute=True):
            done = self.client.post(f"/admin/store/publisher/{self.publisher.pk}/change/", {
                "slug": "acme", "name": "Acme & Co", "website": "", "support_email": "dev@example.org", "description": "", "legal_name": "", "vat_id": "",
                "payout_details": OTHER, "decision_message": "", "members-TOTAL_FORMS": "1", "members-INITIAL_FORMS": "1", "members-0-id": member.pk,
                "members-0-publisher": self.publisher.pk, "members-0-user": member.user_id, "members-0-role": member.role})
        self.assertEqual(done.status_code, 302)
        self.publisher.refresh_from_db()
        self.assertEqual((self.publisher.name, self.publisher.payouts_from), ("Acme & Co", self.today + dt.timedelta(days=7)))
        self.assertEqual([m.to for m in mail.outbox], [["dev@example.org"]])

    @override_settings(PAYOUT_DETAILS_HOLD_DAYS=0)
    def test_the_wait_can_be_switched_off_and_the_mail_stays(self):
        self.sale()
        sent, = self.change(payout_details=OTHER)
        self.assertIn("The next payout goes there", sent.body)
        self.assertNotIn("before 2", sent.body)
        self.assertEqual(len(payouts.build(self.today)), 1)
        self.assertNotContains(self.client.get("/console/publisher/"), "no payout is made")

    def test_the_change_stands_when_the_mail_cannot_go_out(self):
        with mock.patch("ultrastore_portal.billing.paid_to.send_mail", side_effect=OSError("no mail server")), self.assertLogs("ultrastore_portal", "ERROR"):
            self.change(payout_details=OTHER)
        self.assertEqual((self.publisher.payout_details.splitlines()[0], self.publisher.payouts_from), ("Mallory", self.today + dt.timedelta(days=7)))


class AffiliateTests(AffiliateCase):
    def setUp(self):
        super().setUp()
        self.today = timezone.localdate()

    def change(self, **fields) -> None:
        for name, value in fields.items():
            setattr(self.anna, name, value)
        services.save_details(self.anna, list(fields))
        self.anna.refresh_from_db()

    def earned(self) -> None:
        self.follow()
        self.buy()
        self.approve()

    def test_applying_with_details_does_not_wait(self):
        self.earned()
        self.assertIsNone(self.anna.payouts_from)
        self.assertEqual(len(services.build(self.today, self.operator)), 1)

    def test_the_payout_waits_and_is_made_up(self):
        self.earned()
        self.change(payout_details=OTHER)
        self.assertEqual(services.build(self.today, self.operator), [])
        self.assertEqual(self.money()[2:], (D("1.00"), D("0.00"), D("0.00")))             # it stays in the balance
        out = io.StringIO()
        call_command("affiliates", "payouts", stdout=out)
        self.assertIn(f"anna\twaits for {self.today + dt.timedelta(days=7)}", out.getvalue())
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/affiliates/payouts/")
        self.assertContains(page, "<h2>Waiting</h2>")
        self.assertContains(self.client.post(f"/operator/affiliates/{self.anna.pk}/", {"action": "payout"}, follow=True), "nothing is paid there before")
        self.sign_in(self.anna.user.email)
        self.assertContains(self.client.get("/affiliate/"), "no payout is made before")
        self.assertEqual(services.maintain()["made_up"], 0)
        changed_days_ago(self.anna, 7)
        out = io.StringIO()
        call_command("affiliates", "maintain", stdout=out)
        self.assertIn("1 payout(s) made up", out.getvalue())
        payout = AffiliatePayout.objects.get()
        self.assertEqual((payout.amount, payout.until, payout.details), (D("1.00"), self.today, OTHER))
        self.anna.refresh_from_db()
        self.assertEqual((self.anna.payout_waits, services.make_up()), (None, []))

    def test_a_new_skrill_address_waits_too(self):
        self.earned()
        made, = services.build(self.today, self.operator)
        self.change(skrill_email="mallory@example.net")
        self.assertEqual((made.skrill_email, self.anna.payouts_from), ("", self.today + dt.timedelta(days=7)))
        self.earned()
        self.assertEqual(services.build(self.today, self.operator), [])

    def test_a_payout_made_without_details_is_no_way_around_it(self):
        AffiliateProfile.objects.filter(pk=self.anna.pk).update(payout_details="")
        self.anna.refresh_from_db()
        self.earned()
        payout, = services.build(self.today, self.operator)
        self.change(payout_details=OTHER)
        with self.assertRaisesMessage(services.AffiliateError, "nothing is paid there before"):
            services.mark_paid(payout, self.operator, "SEPA 1")
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get(f"/operator/affiliates/payouts/{payout.pk}/"), "pay nothing there before")

    def test_one_who_leaves_and_one_who_is_banned_wait_as_well(self):
        self.earned()
        self.change(payout_details=OTHER)
        closure.request_deletion(self.anna.user)                                          # paid whatever the minimum - but not at once
        self.anna.refresh_from_db()
        self.assertEqual(services.build(self.today, self.operator), [])
        services.sanction(self.anna, self.operator, "ban", rule="2", facts="Spam")
        with self.assertRaisesMessage(services.AffiliateError, "nothing is paid there before"):
            services.settle_ban(self.anna, self.operator)
        self.assertEqual((AffiliatePayout.objects.count(), Commission.objects.get().state), (0, "approved"))
        services.settle_ban(self.anna, self.operator, keep_approved=False)                 # what is forfeited goes nowhere
        self.assertEqual(Commission.objects.get().state, "forfeited")

    def test_the_block_that_came_in_between_holds_the_money(self):
        self.earned()
        self.change(payout_details=OTHER)
        services.build(self.today, self.operator)
        self.anna.refresh_from_db()
        services.sanction(self.anna, self.operator, "block", rule="2", facts="Spam")
        changed_days_ago(self.anna, 7)
        self.assertEqual((services.make_up(), AffiliatePayout.objects.count()), ([], 0))
