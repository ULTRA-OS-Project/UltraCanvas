"""UltraAffiliates as the application asks for it (api/affiliates.py): the
sign-in and its scope, applying and the phone, the numbers, the
commissions, the products with their links, the payouts with their
statement - and that nobody reads anybody else's."""

from __future__ import annotations

import datetime as dt
import re
from decimal import Decimal
from unittest import mock

from django.core import mail
from django.core.cache import cache
from django.db import connection
from django.db.migrations.executor import MigrationExecutor
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts.models import User
from ultrastore_portal import texts
from ultrastore_portal.affiliates import services
from ultrastore_portal.affiliates.models import AffiliateProfile, Click, Commission, Holdback
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant
from ultrastore_portal.store.models import AuditEntry

from .test_affiliates import AffiliateCase
from .test_portal import PASSWORD

ME = "/v1/affiliates/me"


class ApiCase(AffiliateCase):
    def setUp(self):
        super().setUp()
        cache.clear()
        self.carl = User.objects.create_user("carl@example.org", PASSWORD, name="Carl", email_verified=True)

    def token(self, user, scope: str = "openid affiliate") -> dict:
        client = Client.objects.get(client_id="ultraaccount")
        grant = Grant.objects.create(user=user, client=client, scope=scope, auth_time=timezone.now())
        return {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}

    def ask(self, path: str, user=None, method: str = "get", body: dict | None = None, status: int = 200, **more):
        headers = self.token(user) if user is not None else {}
        call = getattr(self.client, method)
        response = call(path, body or {}, content_type="application/json", headers=headers) if method != "get" else call(path, headers=headers)
        self.assertEqual(response.status_code, status, response.content[:400])
        return response.json()

    def application(self, **fields) -> dict:
        return {"handle": "carl.sells", "phone": "+49 170 7654321", "website": "https://carl.example.org", "accept_terms": True, **fields}


class SignInTests(ApiCase):
    def test_the_applications_client_may_ask_for_the_scope(self):
        self.assertIn("affiliate", Client.objects.get(client_id="ultraaccount").allowed_scopes())

    def test_the_migration_leaves_an_installations_own_scopes_alone(self):
        executor = MigrationExecutor(connection)
        module = executor.loader.get_migration("identity", "0004_affiliate_scope")
        allow = next(op for op in module.operations if hasattr(op, "code")).code
        from django.apps import apps
        Client.objects.filter(client_id="ultraaccount").update(scopes="openid email")
        allow(apps, None)
        self.assertEqual(Client.objects.get(client_id="ultraaccount").scopes, "openid email")
        Client.objects.filter(client_id="ultraaccount").update(scopes="openid profile email offline_access recovery_keys cloud_storage")
        allow(apps, None)
        self.assertIn("affiliate", Client.objects.get(client_id="ultraaccount").allowed_scopes())

    def test_nobody_reads_without_signing_in_for_it(self):
        for path in (ME, ME + "/numbers", ME + "/commissions", ME + "/products", ME + "/payouts", ME + "/payouts/1", ME + "/payouts/1/csv"):
            response = self.client.get(path)
            self.assertEqual((response.status_code, response.json()["error"]), (401, "sign_in_required"), path)
            self.assertIn("Bearer", response["WWW-Authenticate"])
            # Signed in, but by an application that did not ask for this.
            response = self.client.get(path, headers=self.token(self.anna.user, "openid profile email"))
            self.assertEqual((response.status_code, response.json()["error"]), (403, "insufficient_scope"), path)
            self.assertIn('scope="affiliate"', response["WWW-Authenticate"])
        self.assertEqual(self.client.get(ME, headers={"Authorization": "Bearer nothing"}).status_code, 401)
        self.assertNotIn("Access-Control-Allow-Origin", self.client.get(ME, headers=self.token(self.anna.user)).headers)

    def test_switched_off_nothing_is_there(self):
        with override_settings(AFFILIATES=False):
            for path in ("/v1/affiliates/programme", ME, ME + "/payouts"):
                self.assertEqual(self.client.get(path, headers=self.token(self.anna.user)).status_code, 404, path)

    @override_settings(AFFILIATE_HOLDBACK_PERCENT=Decimal("5"), AFFILIATE_PAYOUT_MINIMUM=Decimal("25.00"))
    def test_the_programme_in_numbers_is_public(self):
        found = self.ask("/v1/affiliates/programme")
        self.assertEqual({name: found[name] for name in ("base_percent", "super_percent", "link_days", "approval_days", "holdback_percent",
                                                         "holdback_months", "payout_minimum", "can_text", "periods", "caption_most")},
                         {"base_percent": "5", "super_percent": "10", "link_days": 90, "approval_days": 30, "holdback_percent": "5",
                          "holdback_months": 6, "payout_minimum": "25.00", "can_text": True, "periods": [7, 30, 90, 365], "caption_most": 48})
        self.assertEqual((found["own_software_percent"], found["own_hardware_percent"]), ("30", "10"))   # as the settings come
        self.assertEqual(found["qr_colours"][0], "#000000")
        self.assertIn("eighteen", found["terms"])
        with override_settings(AFFILIATE_OWN_PUBLISHERS=[]):   # a store with no products of its own promises none
            found = self.ask("/v1/affiliates/programme")
        self.assertEqual((found["own_software_percent"], found["own_hardware_percent"]), ("", ""))


class ApplyTests(ApiCase):
    def test_applying_and_proving_the_phone(self):
        self.assertEqual(self.ask(ME, self.carl), {"name": "Carl", "email": "carl@example.org", "profile": None})
        self.ask(ME + "/numbers", self.carl, status=404)
        profile = self.ask(ME, self.carl, "post", self.application(recruiter="https://store.example/affiliate/join/anna/"))["profile"]
        self.assertEqual((profile["handle"], profile["state"], profile["phone"], profile["phone_verified"], profile["superaffiliate"]),
                         ("carl.sells", "applied", "+491707654321", False, "anna"))
        self.ask(ME, self.carl, "post", self.application(handle="other"), status=409)
        self.assertEqual(self.ask(ME + "/phone", self.carl, "post"), {"sent": True, "phone": "+491707654321"})
        code = re.match(r"\d{6}", texts.outbox[-1][1]).group()
        wrong = "000000" if code != "000000" else "111111"
        self.assertEqual(self.ask(ME + "/phone/confirm", self.carl, "post", {"code": wrong}, status=400)["error"], "wrong_code")
        self.assertEqual(AffiliateProfile.objects.get(user=self.carl).phone_code_tries, 1)   # a refused try is counted all the same
        self.assertTrue(self.ask(ME + "/phone/confirm", self.carl, "post", {"code": code})["profile"]["phone_verified"])
        self.ask(ME + "/phone", self.carl, "post", status=409)

    def test_five_tries_and_no_more(self):
        self.ask(ME, self.carl, "post", self.application())
        self.ask(ME + "/phone", self.carl, "post")
        code = re.match(r"\d{6}", texts.outbox[-1][1]).group()
        wrong = "000000" if code != "000000" else "111111"
        for _ in range(5):
            self.ask(ME + "/phone/confirm", self.carl, "post", {"code": wrong}, status=400)
        self.ask(ME + "/phone/confirm", self.carl, "post", {"code": code}, status=400)
        self.assertFalse(self.ask(ME, self.carl)["profile"]["phone_verified"])

    def test_a_form_says_what_is_wrong_with_each_field(self):
        found = self.ask(ME, self.carl, "post", {"handle": "Anna", "phone": "0170 1", "website": "no address", "recruiter": "nobody"}, status=400)
        self.assertEqual(found["error"], "invalid")
        self.assertEqual({name: row["code"] for name, row in found["fields"].items()},
                         {"handle": "taken", "phone": "phone", "website": "invalid", "accept_terms": "required", "recruiter": "unknown"})
        self.assertFalse(AffiliateProfile.objects.filter(user=self.carl).exists())
        self.ask(ME, self.carl, "post", self.application(accept_terms=False), status=400)

    def test_the_details_change_and_nothing_else_does(self):
        profile = self.ask(ME, self.anna.user, "put", {"payout_details": "IBAN DE00", "handle": "other", "state": "banned"})["profile"]
        self.assertEqual(self.ask(ME, self.affiliate("bert").user)["profile"]["payouts_from"], "")
        self.assertEqual((profile["payout_details"], profile["handle"], profile["state"], profile["phone"]), ("IBAN DE00", "anna", "active", "+491701234567"))
        self.anna.refresh_from_db()
        self.assertEqual((self.anna.payout_details, self.anna.handle, self.anna.state), ("IBAN DE00", "anna", "active"))
        self.assertIn("website", self.ask(ME, self.anna.user, "put", {"website": "nothing"}, status=400)["fields"])
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.website, "")

    def change(self, **body):
        """The details changed from the application, and the mails it sent."""
        mail.outbox.clear()
        with self.captureOnCommitCallbacks(execute=True):
            self.ask(ME, self.anna.user, "put", body)
        return mail.outbox

    def test_a_change_of_where_the_money_goes_is_mailed(self):
        AffiliateProfile.objects.filter(pk=self.anna.pk).update(payout_details="Anna O'Neill\nDE89 3704 0044 0532 0130 00")
        self.anna.user.name = "Anna & Co"
        self.anna.user.save()
        sent, = self.change(payout_details="Mallory\nGB29 NWBK 6016 1331 9268 19", website="https://anna.example")
        self.assertEqual((sent.to, sent.subject), ([self.anna.user.email], "UltraStore: your bank details for payouts changed"))
        self.assertIn("Hello Anna & Co,", sent.body)
        self.assertIn("before: Anna O'Neill, DE** **** **** **** **30 00", sent.body)
        self.assertIn("now:    Mallory, GB** NWBK **** **** **68 19", sent.body)
        self.assertNotIn("3704", sent.body)
        for link in ("/account/password/reset/", "/affiliate/"):
            self.assertRegex(sent.body, r"https?://\S+" + re.escape(link))
        entry = AuditEntry.objects.get(action="affiliate.paid_to")
        self.assertEqual((entry.target, entry.detail), ("anna", {"changed": ["bank details"]}))
        first = timezone.localdate() + dt.timedelta(days=7)
        self.assertIn("where the store pays your commissions (anna) was changed on", sent.body)
        self.assertIn(f"{first.day} {first:%B %Y}", sent.body)
        self.assertEqual(self.ask(ME, self.anna.user)["profile"]["payouts_from"], first.isoformat())   # for the application to say

    @override_settings(SKRILL_PAY_TO_EMAIL="store@example.org", SKRILL_API_PASSWORD="x" * 12)
    def test_a_skrill_address_that_is_added_is_mailed_too(self):
        sent, = self.change(skrill_email="mallory@example.net")   # it would be paid before the bank account
        self.assertEqual(sent.subject, "UltraStore: your Skrill address for payouts changed")
        self.assertIn("before: none", sent.body)
        self.assertIn("now:    ma***@example.net", sent.body)
        sent, = self.change(skrill_email="", payout_details="IBAN DE00")
        self.assertEqual(sent.subject, "UltraStore: your bank details and Skrill address for payouts changed")

    def test_what_does_not_move_the_money_is_not_mailed(self):
        AffiliateProfile.objects.filter(pk=self.anna.pk).update(payout_details="Anna\nDE89 3704 0044 0532 0130 00")
        self.assertEqual(self.change(website="https://anna.example", legal_name="Anna Example"), [])
        self.assertEqual(self.change(payout_details="Anna\r\nDE89370400440532013000"), [])   # as a browser sends it, without the spaces
        self.ask(ME, self.anna.user, "put", {"payout_details": "Mallory", "website": "nothing"}, status=400)
        self.assertEqual((mail.outbox, AuditEntry.objects.filter(action="affiliate.paid_to").count()), ([], 0))
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.website, "https://anna.example")

    def test_the_page_in_the_browser_mails_it_as_well(self):
        self.sign_in(self.anna.user.email)
        with self.captureOnCommitCallbacks(execute=True):
            self.client.post("/affiliate/edit/", {"payout_details": "Mallory, 12345678"})
        self.assertIn("now:    Mallory, ****5678", mail.outbox[-1].body)

    def test_the_change_stands_when_the_mail_cannot_go_out(self):
        with mock.patch("ultrastore_portal.billing.paid_to.send_mail", side_effect=OSError("no mail server")), self.assertLogs("ultrastore_portal", "ERROR"):
            self.change(payout_details="Anna, 12345678")
        self.anna.refresh_from_db()
        self.assertEqual(self.anna.payout_details, "Anna, 12345678")

    def test_a_pause_and_its_end(self):
        self.assertEqual(self.ask(ME + "/pause", self.anna.user, "post")["profile"]["state"], "paused")
        self.assertEqual(self.ask(ME + "/pause", self.anna.user, "post")["profile"]["state"], "paused")   # twice is once
        self.assertEqual(self.ask(ME + "/resume", self.anna.user, "post")["profile"]["state"], "active")
        bert = self.affiliate("bert", active=False)
        self.ask(ME + "/pause", bert.user, "post", status=409)
        self.ask(ME + "/resume", bert.user, "post", status=409)
        services.sanction(self.anna, self.operator, "ban", rule="2", facts="Spam", evidence="Names Bert")
        self.ask(ME + "/resume", self.anna.user, "post", status=409)

    def test_a_ban_is_shown_and_answered(self):
        services.sanction(self.anna, self.operator, "ban", rule="2", facts="Spam", evidence="Names Bert")
        response = self.client.get(ME, headers=self.token(self.anna.user))
        self.assertNotIn(b"Names Bert", response.content)   # the evidence is given on request
        row = response.json()["profile"]["sanctions"][0]
        self.assertEqual((row["kind"], row["rule"], row["facts"], row["statement"]), ("ban", "2", "Spam", ""))
        path = f"{ME}/sanctions/{row['id']}/statement"
        self.assertIn("It was not me", self.ask(path, self.anna.user, "post", {"statement": "It was not me"})["profile"]["sanctions"][0]["statement"])
        self.ask(path, self.anna.user, "post", {"statement": "  "}, status=400)
        self.ask(path, self.affiliate("bert").user, "post", {"statement": "Nor me"}, status=404)


class NumbersTests(ApiCase):
    def test_the_links_the_clicks_and_the_sales(self):
        self.client.get("/r/anna/org.acme.paid/?s=may")
        self.buy()
        profile = self.ask(ME, self.anna.user)["profile"]
        self.assertTrue(profile["shop_link"].endswith("/r/anna/"))
        self.assertTrue(profile["join_link"].endswith("/affiliate/join/anna/"))
        self.assertEqual((profile["clicks"], profile["clicks_by_product"][0]["app"]), (1, "org.acme.paid"))
        self.assertEqual({name: profile["sums"][0][name] for name in ("currency", "pending", "balance", "paid", "payable")},
                         {"currency": "EUR", "pending": "1.00", "balance": "0.00", "paid": "0.00", "payable": False})
        found = self.ask(ME + "/numbers?days=7", self.anna.user)
        self.assertEqual((found["days"], found["clicks"], found["sales"], found["earned"]), (7, 1, 1, [{"currency": "EUR", "amount": "1.00"}]))
        self.assertEqual((found["campaigns"][0]["label"], found["campaigns"][0]["earned"][0]["amount"]), ("may", "1.00"))
        self.assertEqual((len(found["chart"][0]["weeks"]), found["chart"][0]["weeks"][-1]["links"]), (12, "1.00"))
        for days in ("12", "x", "", "99999999999"):   # not a period: a month
            self.assertEqual(self.ask(f"{ME}/numbers?days={days}", self.anna.user)["days"], 30)
        lines = self.ask(ME + "/commissions", self.anna.user)
        self.assertEqual(lines["total"], 1)
        line = lines["items"][0]
        self.assertEqual((line["basis"], line["state"], line["net"], line["percent"], line["amount"], line["label"], line["payout"]),
                         ("product_link", "pending", "19.90", "5", "1.00", "may", 0))
        self.assertNotIn("buyer@example.org", str(lines))   # never who bought

    def test_the_affiliates_brought_in(self):
        bert = self.affiliate("bert", recruiter="anna")
        self.follow("bert")
        self.buy()
        recruit = self.ask(ME, self.anna.user)["profile"]["recruits"][0]
        self.assertEqual((recruit["handle"], recruit["state"], recruit["earned"]), ("bert", "active", [{"currency": "EUR", "amount": "0.10"}]))
        line = self.ask(ME + "/commissions", self.anna.user)["items"][0]
        self.assertEqual((line["basis"], line["affiliate"], line["amount"]), ("super", "bert", "0.10"))
        self.assertEqual(self.ask(ME, bert.user)["profile"]["superaffiliate"], "anna")

    def test_the_commissions_come_in_pages(self):
        for n in range(3):
            self.follow()
            self.buy(f"buyer{n}@example.org")
        first = self.ask(ME + "/commissions?limit=2", self.anna.user)
        rest = self.ask(ME + "/commissions?limit=2&offset=2", self.anna.user)
        self.assertEqual((first["total"], len(first["items"]), len(rest["items"])), (3, 2, 1))
        self.assertEqual(len({line["id"] for line in first["items"] + rest["items"]}), 3)
        self.assertEqual({line["awaits_delivery"] for line in first["items"]}, {False})   # software: nothing to wait for

    def test_the_products_with_what_they_pay(self):
        self.boost("12")
        row = self.ask(ME + "/products", self.anna.user)["items"][0]
        self.assertEqual((row["app"], row["base"], row["boost"], row["total"]), ("org.acme.paid", "5", "12", "17"))
        self.assertEqual((row["price"], row["currency"], row["pricing"]), ("19.90", "EUR", "one-time"))
        self.assertTrue(row["link"].endswith("/r/anna/org.acme.paid/"))
        self.assertEqual(self.ask(ME + "/products?q=nothing-of-the-kind", self.anna.user)["items"], [])
        self.assertEqual(Click.objects.count(), 0)


class PayoutTests(ApiCase):
    def paid_out(self):
        self.follow()
        self.buy()
        self.approve()
        return self.pay()[0]

    def test_a_payout_and_its_statement(self):
        payout = self.paid_out()
        row = self.ask(ME + "/payouts", self.anna.user)["items"][0]
        self.assertEqual((row["id"], row["amount"], row["currency"], row["state"], row["reference"], row["paid_on"]),
                         (payout.pk, "1.00", "EUR", "paid", "SEPA 1", timezone.localdate().isoformat()))
        found = self.ask(f"{ME}/payouts/{payout.pk}", self.anna.user)
        self.assertEqual((found["commissions"], found["held"], found["taken_back"], found["released"], found["amount"]), ("1.00", "0.00", "0.00", "0.00", "1.00"))
        self.assertEqual((found["lines"][0]["payable"], found["lines"][0]["paid"]), ("1.00", True))
        response = self.client.get(f"{ME}/payouts/{payout.pk}/csv", headers=self.token(self.anna.user))
        self.assertEqual((response.status_code, response["Content-Type"]), (200, "text/csv; charset=utf-8"))
        self.assertIn(b"in_this_payout", response.content)

    def test_nobody_elses(self):
        payout = self.paid_out()
        bert = self.affiliate("bert")
        self.assertEqual(self.ask(ME + "/payouts", bert.user)["items"], [])
        self.ask(f"{ME}/payouts/{payout.pk}", bert.user, status=404)
        self.assertEqual(self.client.get(f"{ME}/payouts/{payout.pk}/csv", headers=self.token(bert.user)).status_code, 404)
        self.assertEqual(self.ask(ME + "/commissions", bert.user)["total"], 0)

    @override_settings(AFFILIATE_HOLDBACK_PERCENT=Decimal("50"))
    def test_what_is_held_back_and_released(self):
        payout = self.paid_out()
        line = self.ask(ME + "/commissions", self.anna.user)["items"][0]
        self.assertEqual((line["held"], line["released"], line["payable"], line["payout"]), ("0.50", False, "0.50", payout.pk))
        self.assertTrue(line["held_until"] > timezone.localdate().isoformat())
        Holdback.objects.update(release_on=timezone.localdate())   # the six months are over
        services.release_due()
        second = services.build(timezone.localdate(), self.operator, self.anna)[0]
        found = self.ask(f"{ME}/payouts/{second.pk}", self.anna.user)
        self.assertEqual((found["amount"], found["released"], found["releases"][0]["amount"], found["lines"]), ("0.50", "0.50", "0.50", []))
        self.assertEqual(Commission.objects.count(), 1)
