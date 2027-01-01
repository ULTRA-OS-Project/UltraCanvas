"""Helping people through /v1/support/: what a person's page opens from and
what may be done then, a lost second factor taken off by two operators and
72 hours, refunds up to a limit and asked for above it, and reports - the
acceptance rules 7 and 10 to 14 of Docs/Research/UltraAdminDesignProposal.md."""

from __future__ import annotations

import datetime as dt
import json
import re
import threading
from decimal import Decimal

from django.conf import settings
from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.db import IntegrityError, connection, transaction
from django.test import Client, TestCase, TransactionTestCase, override_settings, skipUnlessDBFeature
from django.test.utils import CaptureQueriesContext
from django.utils import timezone

from ultrastore_portal import waiting
from ultrastore_portal.accounts import addresses, closure, factor_removal, operators, staff, totp, two_factor
from ultrastore_portal.accounts.models import FactorRemoval, StaffInvitation, TwoFactor
from ultrastore_portal.billing import refunds
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payment, RefundRequest
from ultrastore_portal.feedback import conversations
from ultrastore_portal.feedback import services as feedback
from ultrastore_portal.feedback.models import Entry, Help, Item
from ultrastore_portal.identity.models import SignIn
from ultrastore_portal.reviews.models import AppReview
from ultrastore_portal.storage import services as storage
from ultrastore_portal.store.models import App, AuditEntry, Publisher, PublisherMember, Report

User = get_user_model()
PASSWORD = "a long enough password"


class Support(TestCase):
    """Sam and Sue are support, Fin the finance, Ada the auditor, Alex an admin, Mo a moderator; Anna and Ben are people."""

    def setUp(self):
        cache.clear()
        override = override_settings(PAYMENT_PROVIDER="test", RESTRICTED_SECRET="x", SUPPORT_REFUND_LIMIT=Decimal("50"))
        override.enable()
        self.addCleanup(override.disable)
        self.team, self.session, self.secret = {}, {}, {}
        for name, role in (("sam", "support"), ("sue", "support"), ("fin", "finance"), ("ada", "auditor"), ("alex", "admin"), ("mo", "moderator")):
            self.team[name] = User.objects.create_user(f"{name}@team.example", PASSWORD, name=name.title(), email_verified=True, is_staff=True, operator_roles=[role])
            token, _ = operators.sign_in(None, f"{name}@team.example", PASSWORD)
            self.session[name] = {"Authorization": "Bearer " + token}
            self.factor(self.team[name])
        self.anna = User.objects.create_user("anna@example.org", PASSWORD, name="Anna", email_verified=True)
        self.ben = User.objects.create_user("ben@example.org", PASSWORD, name="Ben", email_verified=True)
        mail.outbox.clear()

    # -- helpers ---------------------------------------------------------
    def factor(self, user) -> None:
        """A second factor with plenty of recovery codes, which are taken
        once each: the tests need more codes than an app shows in a minute."""
        codes = [f"{user.pk:04d}-{n:04d}" for n in range(30)]
        TwoFactor.objects.update_or_create(user=user, defaults={"secret": totp.new_totp_secret(), "enabled_at": timezone.now(), "recovery": [totp.hash_recovery(c) for c in codes]})
        self.secret[user.pk] = codes

    def code(self, name: str) -> str:
        return self.secret[self.team[name].pk].pop()

    def get(self, path: str, who: str, **query):
        return self.client.get("/v1/support/" + path, query, headers=self.session[who])

    def post(self, path: str, who: str, body: dict | None = None):
        with self.captureOnCommitCallbacks(execute=True):
            return self.client.post("/v1/support/" + path, json.dumps(body or {}), content_type="application/json", headers=self.session[who])

    def refused(self, answer, status: int, code: str):
        self.assertEqual((answer.status_code, answer.json().get("error")), (status, code), answer.content)

    def good(self, answer) -> dict:
        self.assertEqual(answer.status_code, 200, answer.content)
        return answer.json()

    def talk(self, **over) -> dict:
        """A conversation, as the source a page is opened from."""
        item = conversations.begin(**{"title": "I need help", "body": "Please.", **over})
        return {"kind": "conversation", "id": item.pk}

    def bought(self, amount: str = "19.00", buyer=None, email: str = "", currency: str = "EUR", cycle: str = "") -> Order:
        publisher, _ = Publisher.objects.get_or_create(slug="nord", defaults={"name": "Nord", "support_email": "nord@example.org", "state": Publisher.APPROVED})
        app, _ = App.objects.get_or_create(app_id="org.nord.paint", defaults={"publisher": publisher, "name": "Nord Paint"})
        count = billing.next_receipt_no()
        order = Order.objects.create(app=app, app_name="Nord Paint", amount=Decimal(amount), list_price=Decimal(amount), currency=currency, provider="test", status=Order.PAID, buyer=buyer,
                                     payer_email=email or (buyer.email if buyer else "guest@example.org"), paid_at=timezone.now(), receipt_no=count, licence_id=f"L{count:05d}", cycle=cycle)
        Payment.objects.create(order=order, kind=Payment.SALE, amount=order.amount, currency=currency, provider_transaction=f"T{count}", receipt_no=count)
        return order


class PersonTests(Support):
    def test_a_page_is_opened_from_something_and_that_is_written_down(self):
        self.refused(self.post("people/open", "sam", {"account": str(self.anna.pk)}), 400, "reason_needed")
        self.refused(self.post("people/open", "sam", {"account": str(self.anna.pk), "from": {"kind": "reason", "reason": "me"}}), 400, "reason_needed")
        self.refused(self.post("people/open", "sam", {"account": "anna@example.org", "from": {"kind": "curiosity"}}), 400, "bad_source")
        self.assertFalse(AuditEntry.objects.filter(action="person.open").exists())
        order, talk = self.bought(buyer=self.anna), self.talk(author=self.anna)
        opened = ((talk, {"opened_from": "conversation", "which": str(talk["id"])}), ({"kind": "order", "id": order.public_id}, {"opened_from": "order", "which": order.public_id}),
                  ({"kind": "reason", "reason": "A letter from the police, 12 May"}, {"opened_from": "reason", "message": "A letter from the police, 12 May"}))
        for given, said in opened:
            page = self.good(self.post("people/open", "sam", {"from": given, **({"account": "anna@example.org"} if given["kind"] == "reason" else {})}))
            self.assertEqual((page["email"], page["source"]["kind"]), ("anna@example.org", given["kind"]))
            entry = AuditEntry.objects.filter(action="person.open").first()
            self.assertEqual((entry.actor, entry.target, entry.detail), (self.team["sam"], str(self.anna.pk), said))
        self.assertEqual([h["by"] for h in page["history"]], ["sam@team.example"] * 3, "and whoever comes next reads it")

    def test_each_block_only_for_its_area(self):
        self.bought(buyer=self.anna)
        given = {"account": "anna@example.org", "from": {"kind": "reason", "reason": "A check of ours"}}
        page = self.good(self.post("people/open", "sam", given))
        self.assertEqual(([o["name"] for o in page["orders"]], page["storage"]["files"], page["two_factor"]["on"]), (["Nord Paint"], 0, False))
        self.assertTrue({"orders", "conversations", "publishers"} <= set(page))
        self.assertNotIn("staff", page["may"])
        self.assertEqual(self.good(self.post("people/open", "ada", given))["may"], [], "an auditor reads, and does nothing")
        for who in ("mo", "fin"):
            self.refused(self.post("people/open", who, given), 403, "forbidden")
        words = json.dumps(page)
        for never in ("password", "secret", "licence\""):
            self.assertNotIn(never, words)

    def test_who_is_talking_decides(self):
        known, address, nobody = self.talk(author=self.anna), self.talk(email="anna@example.org"), self.talk()
        everything = ["sign_out", "factor", "storage_stop", "storage_allow", "write"]
        self.assertEqual(self.good(self.post("people/open", "sam", {"from": known}))["may"], everything)
        page = self.good(self.post("people/open", "sam", {"from": address}))
        self.assertEqual((page["email"], page["source"]["trust"], page["may"]), ("anna@example.org", "address", ["sign_out", "factor"]))
        # Nobody known: no page, and no action - also not by asking the server directly.
        self.factor(self.anna)
        for path, body in (("people/open", {}), (f"people/{self.anna.pk}/sign-out", {}), (f"people/{self.anna.pk}/storage", {"do": "stop", "why": "x"}),
                           (f"people/{self.anna.pk}/factor", {"code": self.code("sam")})):
            self.refused(self.post(path, "sam", {**body, "from": nobody}), 403, "nobody_known")
        # A proved address is enough for a lost sign-in only.
        self.refused(self.post(f"people/{self.anna.pk}/storage", "sam", {"do": "stop", "why": "x", "from": address}), 403, "address_only")
        # A conversation is about the account it is with, and about no other.
        for given in (known, address):
            for path in (f"people/{self.ben.pk}/sign-out", f"people/{self.ben.pk}/factor"):
                self.refused(self.post(path, "sam", {"from": given}), 403, "another_account")
        self.refused(self.post("people/open", "sam", {"from": self.talk(email="nobody@example.org")}), 404, "no_such_account")
        self.assertFalse(FactorRemoval.objects.exists())

    def test_signed_out_everywhere(self):
        browser = Client()
        browser.force_login(self.anna)
        SignIn.objects.create(user=self.anna)
        page = self.good(self.post(f"people/{self.anna.pk}/sign-out", "sam", {"from": self.talk(author=self.anna)}))
        self.assertEqual(page["signed_in"]["browsers"], 0)
        self.assertEqual(AuditEntry.objects.filter(action="account.signed_out", target=str(self.anna.pk)).count(), 1)
        self.refused(self.post(f"people/{self.anna.pk}/sign-out", "ada", {}), 403, "forbidden")

    def test_an_operators_account_is_an_admins(self):
        given = {"from": self.talk(author=self.team["fin"])}
        self.assertEqual(self.good(self.post("people/open", "sam", given))["may"], ["write"])
        self.refused(self.post(f"people/{self.team['fin'].pk}/sign-out", "sam", given), 403, "operators_account")
        self.good(self.post(f"people/{self.team['fin'].pk}/sign-out", "alex", given))

    def test_storage_is_stopped_and_the_person_can_answer(self):
        why = {"kind": "reason", "reason": "Report 12: copies of films"}
        page = self.good(self.post(f"people/{self.anna.pk}/storage", "sam", {"do": "stop", "why": "Copies of films", "from": why}))
        self.assertEqual(page["storage"]["stopped"], "Copies of films")
        begun = Help.objects.get(item__author=self.anna)
        self.assertEqual((begun.channel, begun.about_ref, begun.item.status), ("team", "storage", "clarifying"))
        self.assertEqual(len(mail.outbox), 1, "one mail, with the way to the conversation")
        self.assertIn(f"/help/{begun.public_id}/", mail.outbox[0].body)
        self.refused(self.post(f"people/{self.anna.pk}/storage", "sam", {"do": "amount", "gigabytes": "20", "why": "x", "from": why}), 403, "forbidden")
        page = self.good(self.post(f"people/{self.anna.pk}/storage", "alex", {"do": "amount", "gigabytes": "20", "why": "A gift", "from": why}))
        self.assertEqual(Decimal(page["storage"]["own_gigabytes"]), 20)
        self.refused(self.post(f"people/{self.anna.pk}/storage", "sam", {"do": "allow", "why": "", "from": why}), 400, "invalid")
        self.assertEqual(self.good(self.post(f"people/{self.anna.pk}/storage", "sam", {"do": "allow", "why": "Were their own", "from": why}))["storage"]["stopped"], "")

    def test_the_search_finds_what_is_exactly_that(self):
        order, talk = self.bought(buyer=self.anna), self.talk(author=self.anna, title="Where is it?")
        guest = self.bought(email="anna@example.org")
        found = self.good(self.post("search", "sam", {"q": " Anna@Example.org "}))
        self.assertEqual(([p["id"] for p in found["people"]], {o["id"] for o in found["orders"]}, [c["id"] for c in found["conversations"]]),
                         ([str(self.anna.pk)], {order.public_id, guest.public_id}, [talk["id"]]))
        for part in ("anna", "example.org", "@example.org", "L0000", order.public_id[:10]):
            found = self.good(self.post("search", "sam", {"q": part}))
            self.assertEqual([found[k] for k in ("people", "orders", "conversations", "reports")], [[], [], [], []], part)
        for exact in (order.public_id, order.licence_id, str(order.receipt_no), order.payments.get().provider_transaction):
            self.assertEqual([o["id"] for o in self.good(self.post("search", "sam", {"q": exact}))["orders"]], [order.public_id], exact)
        # Each role finds what it opens.
        found = self.good(self.post("search", "mo", {"q": "anna@example.org"}))
        self.assertEqual((found["people"], found["orders"], found["conversations"]), ([], [], []), "a moderator opens neither people nor orders")
        self.assertEqual(self.good(self.post("search", "fin", {"q": "anna@example.org"}))["people"], [])
        self.assertEqual(self.good(self.post("search", "mo", {"q": str(talk["id"])}))["conversations"][0]["title"], "Where is it?")
        said = json.dumps([e.detail for e in AuditEntry.objects.filter(action="person.search")]) + "".join(AuditEntry.objects.filter(action="person.search").values_list("target", flat=True))
        self.assertNotIn("@", said, "the log names an account by its number")


class FactorTests(Support):
    def setUp(self):
        super().setUp()
        self.factor(self.anna)
        self.at = self.talk(email="anna@example.org")

    def ask(self, who: str = "sam", at: dict | None = None, **over):
        return self.post(f"people/{self.anna.pk}/factor", who, {"from": at or self.at, "code": self.code(who), **over})

    def confirm(self, who: str, pk: int | None = None, **over):
        return self.post(f"factors/{pk or FactorRemoval.objects.first().pk}/confirm", who, {"code": self.code(who), **over})

    def later(self, hours: float) -> None:
        for row in FactorRemoval.objects.filter(due_at__isnull=False):
            FactorRemoval.objects.filter(pk=row.pk).update(due_at=row.due_at - dt.timedelta(hours=hours))

    def test_two_operators_and_72_hours(self):
        page = self.good(self.ask())
        self.assertEqual((page["factor_removal"]["waits_for"], page["factor_removal"]["asked_by"], page["factor_removal"]["yours"]), ("operator", "Sam", True))
        self.assertEqual(mail.outbox, [], "nobody is told before a second operator looked")
        self.assertEqual(Help.objects.filter(item__author=self.anna).count(), 0)
        # It waits for the others, not for Sam.
        waits = lambda who: next(g for g in waiting.describe(self.team[who])["groups"] if g["kind"] == "factors")["count"]   # noqa: E731
        self.assertEqual((waits("sam"), waits("sue")), (0, 1))
        self.refused(self.confirm("sam"), 400, "invalid")
        self.assertTrue(two_factor.is_on(self.anna))
        row = self.good(self.confirm("sue"))
        self.assertEqual((row["waits_for"], row["confirmed_by"]), ("person", "Sue"))
        due = FactorRemoval.objects.get().due_at - timezone.now()
        self.assertTrue(dt.timedelta(hours=71, minutes=59) < due <= dt.timedelta(hours=72))
        # The person is told: by mail, in the browser, and as a conversation.
        self.assertEqual(mail.outbox[-1].to, ["anna@example.org"])
        self.assertIn("IF THAT WAS NOT YOU", mail.outbox[-1].body)
        browser = Client()
        browser.force_login(self.anna)
        self.assertContains(browser.get("/account/"), "stop it now")
        self.assertContains(browser.get("/"), "stop it now")
        self.assertEqual(Help.objects.get(item__author=self.anna).channel, "team")
        # Not a minute earlier, and then it is off. The password stays what it is.
        self.later(71.9)
        self.assertEqual(factor_removal.carry_out_due(), 0)
        self.assertTrue(two_factor.is_on(self.anna))
        self.later(0.2)
        with self.captureOnCommitCallbacks(execute=True):
            self.assertEqual(factor_removal.maintain(), 1)
        self.anna.refresh_from_db()
        self.assertEqual((two_factor.is_on(self.anna), self.anna.check_password(PASSWORD)), (False, True))
        self.assertIn("is off", mail.outbox[-1].subject)
        self.assertEqual([e.action for e in AuditEntry.objects.filter(target=str(self.anna.pk), action__startswith="account.factor").order_by("id")],
                         ["account.factor_removal_asked", "account.factor_removal_confirmed", "account.factor_removed"])

    def test_nobody_waits_for_the_night(self):
        self.ask(), self.confirm("sue")
        self.later(73)
        answer = Client().post("/account/signin/", {"username": "anna@example.org", "password": PASSWORD})
        self.assertEqual(answer["Location"], "/console/", "signed in, and not asked for a code")
        self.assertFalse(TwoFactor.objects.filter(user=self.anna).exists())

    def test_one_operator_alone_never(self):
        # Every role at once is still one person.
        self.team["sam"].operator_roles = ["admin", "support", "finance"]
        self.team["sam"].save()
        self.good(self.ask())
        for _ in range(3):
            self.refused(self.confirm("sam"), 400, "invalid")
        # Nor does a deleted starter, or one who is no operator any more, make two of one.
        FactorRemoval.objects.update(started_by=None)
        self.refused(self.confirm("sam"), 400, "invalid")
        self.refused(self.confirm("ada"), 403, "forbidden")
        self.assertTrue(two_factor.is_on(self.anna))
        self.assertIsNone(FactorRemoval.objects.get().confirmed_at)
        # The database has room for one open at a time, where it can say so (MySQL and MariaDB cannot: there start() alone does).
        if not connection.features.supports_partial_indexes:
            return
        with self.assertRaises(IntegrityError), transaction.atomic():
            FactorRemoval.objects.create(user=self.anna, conversation=1)

    def test_the_operators_own_code_is_asked_for(self):
        for given, code in ({"code": ""}, "two_factor_required"), ({"code": "000000"}, "two_factor_required"):
            self.refused(self.ask(**given), 401, code)
        TwoFactor.objects.filter(user=self.team["sam"]).delete()
        self.refused(self.ask(code="1"), 403, "two_factor_missing")
        self.assertFalse(FactorRemoval.objects.exists())
        self.good(self.ask("sue"))
        self.factor(self.team["sam"])
        for _ in range(8):   # two were wrong before
            self.refused(self.confirm("sam", code="wrong-code"), 401, "two_factor_required")
        self.refused(self.confirm("sam", code="wrong-code"), 429, "too_many")

    def test_that_was_not_me(self):
        self.ask(), self.confirm("sue")
        link = re.search(r"/account/factor-removal/\S+", mail.outbox[-1].body).group()
        stranger = Client()
        self.assertContains(stranger.get(link), "That was not me")
        self.assertIsNone(FactorRemoval.objects.get().stopped_at, "a mail server that opens the link stops nothing")
        self.later(71.99)   # in the last minute
        self.assertContains(stranger.post(link), "stays on")
        self.later(5)
        self.assertEqual(factor_removal.carry_out_due(), 0)
        self.assertTrue(two_factor.is_on(self.anna))
        self.assertContains(stranger.get(link), "This is over")
        self.assertEqual(stranger.get(link[:-5] + "abcd/").status_code, 200)
        note = Entry.objects.filter(item_id=self.at["id"], kind=Entry.NOTE).latest("id")
        self.assertIn("that was not me", note.body)
        # Tried again the same day: the admins are warned, and whoever confirms reads it.
        mail.outbox.clear()
        page = self.good(self.ask("sue"))
        self.assertTrue(page["factor_removal"]["again"])
        self.assertEqual([m.to for m in mail.outbox], [["alex@team.example"]])
        self.assertIn("asked for again", next(g for g in waiting.describe(self.team["sam"])["groups"] if g["kind"] == "factors")["items"][0]["title"])
        FactorRemoval.objects.filter(stopped_at__isnull=False).update(stopped_at=timezone.now() - dt.timedelta(hours=25))
        FactorRemoval.objects.filter(stopped_at__isnull=True).delete()
        self.assertFalse(self.good(self.ask("sue"))["factor_removal"]["again"])

    def test_signing_in_with_it_stops_it(self):
        self.ask(), self.confirm("sue")
        browser = Client()
        browser.post("/account/signin/", {"username": "anna@example.org", "password": PASSWORD})
        browser.post("/account/signin/code/", {"code": self.secret[self.anna.pk].pop()})
        self.assertEqual(FactorRemoval.objects.get().stopped_by, "factor")
        self.assertNotContains(browser.get("/account/"), "stop it now")

    def test_the_team_gives_up_and_what_is_left_of_it(self):
        self.ask()
        pk = FactorRemoval.objects.get().pk
        self.assertEqual([f["yours"] for f in self.good(self.get("factors", "sam"))["factors"]], [True])
        self.refused(self.post(f"factors/{pk}/stop", "sue", {"why": " "}), 400, "invalid")
        self.good(self.post(f"factors/{pk}/stop", "sue", {"why": "Did not know the last order"}))
        self.refused(self.confirm("sue", pk), 400, "invalid")
        FactorRemoval.objects.update(stopped_at=timezone.now() - dt.timedelta(days=91))
        factor_removal.maintain()
        self.assertFalse(FactorRemoval.objects.exists())
        self.ask()
        closure.erase(self.anna)
        self.assertFalse(FactorRemoval.objects.exists())

    def test_only_from_a_conversation_with_them_and_an_operators_only_by_admins(self):
        self.refused(self.ask(at={"kind": "reason", "reason": "They rang me up"}), 403, "ask_them")
        self.refused(self.ask(at=self.talk(author=self.ben)), 403, "another_account")
        fin = self.team["fin"]
        given = {"from": self.talk(email=fin.email)}
        self.refused(self.post(f"people/{fin.pk}/factor", "sam", {**given, "code": self.code("sam")}), 403, "operators_account")
        self.good(self.post(f"people/{fin.pk}/factor", "alex", {**given, "code": self.code("alex")}))
        self.refused(self.confirm("sam"), 400, "invalid")
        TwoFactor.objects.filter(user=self.ben).delete()
        self.refused(self.post(f"people/{self.ben.pk}/factor", "sam", {"from": self.talk(author=self.ben), "code": self.code("sam")}), 400, "invalid")


class RefundTests(Support):
    def refund(self, order, who: str = "sam", **over):
        return self.post(f"orders/{order.public_id}/refund", who, {"once": "0123456789", "code": self.code(who), **over})

    def test_up_to_the_limit_at_once(self):
        order = self.bought("49.00", buyer=self.anna)
        full = self.good(self.get(f"orders/{order.public_id}", "sam"))
        self.assertEqual((full["left"], full["limit"], full["may"]), ("49.00", "50.00", ["refund"]))
        done = self.good(self.refund(order))
        self.assertEqual((done["state"], done["order"]["status"], done["order"]["refunded"]), ("made", "refunded", "49.00"))
        self.assertIsNone(self.good(self.get(f"orders/{order.public_id}", "fin"))["limit"], "the finance has none")
        for who in ("ada", "mo"):
            self.refused(self.refund(self.bought(buyer=self.anna), who), 403, "forbidden")

    def test_a_changed_request_does_not_get_around_it(self):
        order = self.bought("89.00", buyer=self.anna)
        asked = self.good(self.refund(order, note="Bought twice by mistake"))
        self.assertEqual((asked["state"], asked["order"]["refunded"], asked["order"]["request"]["amount"]), ("asked", "0.00", "89.00"))
        self.assertFalse(Payment.objects.filter(kind=Payment.REFUND).exists(), "no money moved")
        # Nor in parts, by a word of the sender, in another currency, or by asking and deciding oneself.
        other = self.bought("89.00", buyer=self.anna)
        self.assertEqual(self.good(self.refund(other, amount="45.00"))["state"], "made")
        self.assertEqual(self.good(self.refund(other, amount="10.00", note="the rest", limit="1000", state="made", once="another-one"))["state"], "asked")
        other.refresh_from_db()
        self.assertEqual(other.refunded, Decimal("45.00"))
        self.assertEqual(self.good(self.refund(self.bought("5.00", buyer=self.anna, currency="USD"), note="In dollars"))["state"], "asked")
        request = RefundRequest.objects.get(order=order)
        self.refused(self.post(f"refunds/{request.pk}/decide", "sam", {"make": True, "code": self.code("sam")}), 403, "forbidden")
        self.refused(self.refund(self.bought("89.00", buyer=self.anna)), 400, "bad_request")   # says nothing why
        self.refused(self.refund(order, note="Once more"), 409, "asked_already")

    def test_asked_for_twice_it_is_made_once(self):
        """The answer was lost on the way, and the button is pressed again."""
        order = self.bought("49.00", buyer=self.anna)
        for _ in range(2):
            done = self.good(self.refund(order, amount="45.00"))   # more than is left, and more than the limit, the second time
            self.assertEqual((done["state"], done["order"]["refunded"]), ("made", "45.00"))
        self.assertEqual(Payment.objects.filter(order=order, kind=Payment.REFUND).count(), 1)
        self.refused(self.refund(order, amount="2.00"), 409, "already_made")
        self.assertEqual(self.good(self.refund(order, amount="2.00", once="another-one"))["order"]["refunded"], "47.00")
        # The name is the order's: another order has its own.
        self.assertEqual(self.good(self.refund(self.bought(buyer=self.anna)))["state"], "made")

    def test_the_finance_decides(self):
        talk = self.talk(author=self.anna)
        order = self.bought("89.00", buyer=self.anna)
        self.good(self.refund(order, note="Bought twice", **{"from": talk}))
        group = next(g for g in waiting.describe(self.team["fin"])["groups"] if g["kind"] == "refunds")
        self.assertEqual((group["count"], group["yours"], group["items"][0]["title"], group["items"][0]["target"]), (1, True, "89.00 EUR: Nord Paint", {"kind": "refund", "id": order.public_id}))
        pk = self.good(self.get("refunds", "fin"))["requests"][0]["id"]
        self.refused(self.post(f"refunds/{pk}/decide", "fin", {"make": True}), 401, "two_factor_required")
        # Another amount sent along changes nothing: it is made as it was asked for.
        done = self.good(self.post(f"refunds/{pk}/decide", "fin", {"make": True, "amount": "500.00", "code": self.code("fin")}))
        self.assertEqual((done["refunded"], done["status"], done["request"]), ("89.00", "refunded", None))
        self.refused(self.post(f"refunds/{pk}/decide", "fin", {"make": True, "code": self.code("fin")}), 409, "decided_already")
        self.assertIn("The refund of 89.00 EUR is made.", Entry.objects.get(item_id=talk["id"], kind=Entry.NOTE).body)
        # Declined, with a reason; and taken back by whoever asked.
        second = self.bought("70.00", buyer=self.anna)
        self.good(self.refund(second, note="Does not like it"))
        pk = RefundRequest.objects.get(order=second).pk
        self.refused(self.post(f"refunds/{pk}/decide", "fin", {"make": False}), 400, "bad_request")
        self.assertIsNone(self.good(self.post(f"refunds/{pk}/decide", "fin", {"make": False, "answer": "Used for a year"}))["request"])
        self.good(self.refund(second, note="Asked again"))
        pk = RefundRequest.objects.get(order=second, decided_at__isnull=True).pk
        self.refused(self.post(f"refunds/{pk}/withdraw", "sue"), 404, "no_such_request")
        self.good(self.post(f"refunds/{pk}/withdraw", "sam"))
        self.assertEqual(Order.objects.get(pk=second.pk).refunded, 0)

    def test_nobody_decides_on_their_own(self):
        order = self.bought("89.00", buyer=self.anna)
        self.good(self.refund(order, note="Bought twice"))
        self.team["sam"].operator_roles = ["support", "finance"]
        self.team["sam"].save()
        pk = RefundRequest.objects.get().pk
        self.refused(self.post(f"refunds/{pk}/decide", "sam", {"make": True, "code": self.code("sam")}), 403, "your_own")
        self.assertNotIn("decide", self.good(self.get(f"orders/{order.public_id}", "sam"))["may"])

    def test_of_the_person_in_the_conversation(self):
        annas, guests = self.bought(buyer=self.anna), self.bought(email="guest@example.org")
        for order, talk, code in ((annas, self.talk(author=self.ben), "another_buyer"), (annas, self.talk(email="guest@example.org"), "another_buyer"), (annas, self.talk(), "nobody_known")):
            self.refused(self.refund(order, **{"from": talk}), 403, code)
        self.assertEqual(self.good(self.refund(guests, **{"from": self.talk(email="guest@example.org")}))["state"], "made")
        self.assertEqual(self.good(self.refund(annas, **{"from": self.talk(author=self.anna)}))["state"], "made")

    def test_the_operators_page_has_the_same_limit(self):
        order = self.bought("89.00", buyer=self.anna)
        browser = Client()
        browser.force_login(self.team["sam"])
        page = f"/operator/orders/{order.pk}/"
        self.assertContains(browser.get(page), "You give back up to <b>50.00 EUR</b> of it alone")
        self.assertContains(browser.post(page, {"note": "Twice", "once": "abcdefgh"}, follow=True), "This cannot be undone")
        self.assertContains(browser.post(page, {"note": "Twice", "once": "abcdefgh", "code": self.code("sam")}, follow=True), "it is asked for")
        self.assertContains(browser.get(page), "Take it back")
        boss = Client()
        boss.force_login(self.team["fin"])
        self.assertContains(boss.get(page), "Give 89.00 EUR back")
        self.assertContains(boss.post(page, {"action": "make", "request": RefundRequest.objects.get().pk, "code": self.code("fin")}, follow=True), "The refund is made.")
        order.refresh_from_db()
        self.assertEqual((order.refunded, order.status), (Decimal("89.00"), Order.REFUNDED))

    def test_lists_and_the_recurring_payment(self):
        order = self.bought("19.00", buyer=self.anna, cycle="month")
        found = self.good(self.get("orders", "ada", limit="1"))
        self.assertEqual((found["total"], found["orders"][0]["id"], found["orders"][0]["status_name"]), (1, order.public_id, "Paid"))
        self.assertEqual(self.good(self.get("orders", "ada", state="refunded"))["total"], 0)
        self.refused(self.get("orders", "mo"), 403, "forbidden")
        self.refused(self.get("orders/nothing", "ada"), 404, "no_such_order")
        Order.objects.update(recurring_end_due=True, rec_payment_id="R1")
        self.assertIn("end_recurring", self.good(self.get(f"orders/{order.public_id}", "sam"))["may"])
        self.assertFalse(self.good(self.post(f"orders/{order.public_id}/end-recurring", "sam"))["subscription"]["end_due"])


class BesideTests(Support):
    def test_an_order_beside_a_question_only_for_who_opens_orders(self):
        order = self.bought(buyer=self.anna)
        item = conversations.begin(title="Where is it?", body="x", author=self.anna, about=f"order:{order.public_id}")
        read = lambda who: self.client.get(f"/feedback/v1/admin/items/{item.pk}", headers=self.session[who])   # noqa: E731
        self.assertEqual(read("sam").json()["help"]["about"]["id"], order.public_id)
        self.assertEqual(self.get(f"orders/{order.public_id}", "sam").status_code, 200)
        self.assertNotIn(order.public_id, read("mo").content.decode())
        self.refused(self.get(f"orders/{order.public_id}", "mo"), 403, "forbidden")


class ReportTests(Support):
    def test_a_report_and_what_it_is_about(self):
        order = self.bought(buyer=self.anna)
        PublisherMember.objects.create(publisher=order.app.publisher, user=self.ben, role=PublisherMember.OWNER)
        report = Report.objects.create(target="org.nord.paint", kind="malware", text="It sends my files away.", reporter="eve@example.org")
        self.assertEqual(self.good(self.get("reports", "mo", state="open"))["total"], 1)
        full = self.good(self.get(f"reports/{report.pk}", "mo"))
        self.assertEqual((full["app"]["name"], full["app"]["may"], full["may"], full["reporter"]), ("Nord Paint", ["suspend"], ["decide"], "eve@example.org"))
        self.assertEqual(self.good(self.get(f"reports/{report.pk}", "ada"))["may"], [])
        # From the report to whoever publishes it - for who opens people.
        self.assertEqual(self.good(self.post("people/open", "sam", {"from": {"kind": "report", "id": report.pk}}))["email"], "ben@example.org")
        self.refused(self.post("apps/org.nord.paint/suspend", "mo", {"reason": " "}), 400, "invalid")
        self.assertTrue(self.good(self.post("apps/org.nord.paint/suspend", "mo", {"reason": "It sends files away"}))["suspended"])
        self.assertFalse(self.good(self.post("apps/org.nord.paint/reinstate", "mo"))["suspended"])
        self.assertEqual(self.post("apps/org.nord.paint/delete", "mo").status_code, 404)
        self.refused(self.post("apps/org.nord.paint/suspend", "fin", {"reason": "x"}), 403, "forbidden")
        done = self.good(self.post(f"reports/{report.pk}/decide", "mo", {"action": "resolve", "findings": "True", "outcome": "We took it off."}))
        self.assertEqual((done["state"], done["handled_by"]), ("resolved", "Mo"))
        self.refused(self.post(f"reports/{report.pk}/decide", "sam", {"action": "dismiss", "outcome": "No"}), 409, "decided_already")

    def test_a_review_off_the_page_and_back(self):
        app = self.bought(buyer=self.anna).app
        review = AppReview.objects.create(app=app, author=self.anna, rating=1, title="Bad", text="Names a person.", name="Anna")
        report = Report.objects.create(target_kind="review", target=review.target, kind="privacy", text="That is me.")
        self.assertEqual(self.good(self.get(f"reports/{report.pk}", "sam"))["review"]["title"], "Bad")
        # A list says what it is about, not only the number it is kept under.
        gone = Report.objects.create(target_kind="app", target="org.gone.app", kind="other", text="Where is it?")
        names = {row["id"]: row["target_name"] for row in self.good(self.get("reports", "sam", state="open"))["reports"]}
        self.assertEqual((names[report.pk], names[gone.pk]), ("Nord Paint", "org.gone.app"))
        self.refused(self.post(f"reviews/{review.pk}/remove", "sam", {}), 400, "invalid")
        self.assertEqual(self.good(self.post(f"reviews/{review.pk}/remove", "sam", {"reason": "It names a person"}))["may"], ["restore"])
        self.assertEqual(self.good(self.post(f"reviews/{review.pk}/restore", "sam"))["removed_at"], "")
        self.assertEqual(self.good(self.post("people/open", "sam", {"from": {"kind": "report", "id": report.pk}}))["email"], "anna@example.org")
        self.refused(self.post("shared/stop", "sam", {"word": "nothing", "because": "x"}), 400, "invalid")


class WhoseTests(Support):
    """What opens something belongs to exactly who it opens for."""

    def test_an_address_that_only_looks_alike(self):
        """Where the database takes á for a, or ı for i, a mailbox at another
        domain opens nothing of this one (MySQL's usual collation does)."""
        self.factor(self.anna)
        self.bought(email="anna@example.org")
        self.talk(email="anna@example.org", title="My private question")
        other = "anna@ex\u00e1mple.org"
        self.assertEqual([c for c in conversations.choices(email=other) if c[0].startswith("order:")], [])
        self.assertEqual(len([c for c in conversations.choices(email="anna@example.org") if c[0].startswith("order:")]), 1)
        self.assertEqual(conversations.of_address(other), [])
        self.assertEqual(len(conversations.of_address("anna@example.org")), 1)
        self.refused(self.post("people/open", "sam", {"from": self.talk(email=other)}), 404, "no_such_account")
        self.assertFalse(addresses.same("kim@gmail.com", "kim@gma\u0131l.com"))
        self.assertTrue(addresses.same(" Kim@Gmail.com", "kim@gmail.com"))
        self.assertIsNone(addresses.account_of(other))
        self.bought(email="kim@gmail.com")
        for alike in ("kim@gma\u0131l.com", "kim@gm\u00e1il.com"):
            self.assertEqual([c for c in conversations.choices(email=alike) if c[0].startswith("order:")], [], alike)
        self.assertEqual(addresses.account_of("Anna@Example.org"), self.anna)
        self.assertEqual(list(billing.bought_by(self.anna).values_list("payer_email", flat=True)), ["anna@example.org"])

    def test_the_log_names_what_it_was_opened_from(self):
        order = self.bought(buyer=self.ben)
        source = {"kind": "order", "id": order.public_id}
        self.refused(self.post("people/open", "sam", {"from": source, "account": "anna@example.org"}), 403, "another_account")
        self.assertEqual(self.good(self.post("people/open", "sam", {"from": source, "account": str(self.ben.pk)}))["email"], self.ben.email)
        self.assertFalse(AuditEntry.objects.filter(action="person.open", target=str(self.anna.pk)).exists())

    def test_a_second_factor_is_asked_for_by_the_person(self):
        """Not by an operator who writes first and takes their own words for a request."""
        self.factor(self.anna)
        item = conversations.begin_by_team(who={"id": str(self.team["sam"].pk), "name": "Sam"}, author=self.anna, about="account", title="Hello there", body="Hi")
        source = {"from": {"kind": "conversation", "id": item.pk}}
        self.refused(self.post(f"people/{self.anna.pk}/factor", "sam", {**source, "code": self.code("sam")}), 403, "ask_them")
        wish = Item.objects.create(kind="feature", title="A dark theme", author=self.anna, author_name="Anna")
        self.refused(self.post(f"people/{self.anna.pk}/factor", "sam", {"from": {"kind": "conversation", "id": wish.pk}, "code": self.code("sam")}), 403, "ask_them")
        item.entries.create(kind=Entry.COMMENT, author=self.anna, author_name="Anna", body="I have lost my telephone")
        self.good(self.post(f"people/{self.anna.pk}/factor", "sam", {**source, "code": self.code("sam")}))

    def test_a_new_factor_is_not_the_lost_one(self):
        self.factor(self.anna)
        browser = Client()
        browser.force_login(self.anna)
        for change in ("disable", "new"):
            row = factor_removal.start(self.anna, self.team["sam"], conversation=self.talk(author=self.anna)["id"])
            factor_removal.confirm(row.pk, self.team["sue"])
            if change == "disable":
                browser.post("/account/two-factor/", {"action": "disable", "password-password": PASSWORD})
                self.assertIsNone(factor_removal.open_of(self.anna), "ended at once, not when it is due")
            else:   # set up anew without the page, in whatever way: it is younger than what was lost
                TwoFactor.objects.filter(user=self.anna).update(enabled_at=timezone.now() + dt.timedelta(hours=1))
            FactorRemoval.objects.filter(pk=row.pk).update(due_at=timezone.now() - dt.timedelta(minutes=1))
            self.assertEqual(factor_removal.maintain(), 0)
            row.refresh_from_db()
            self.assertEqual((row.done_at, row.stopped_by), (None, FactorRemoval.FACTOR))
            self.factor(self.anna)
        self.assertTrue(two_factor.is_on(self.anna))

    def test_the_team_does_not_read_their_link(self):
        """Who presses "That was not me" is taken for the person."""
        self.factor(self.anna)
        row = factor_removal.start(self.anna, self.team["sam"], conversation=self.talk(author=self.anna)["id"])
        factor_removal.confirm(row.pk, self.team["sue"])
        item = Item.objects.get(title__startswith="Two-factor sign-in will be taken off")
        self.assertIn("/factor-removal/", feedback.entries(item, viewer=self.anna)[0]["body"] if feedback.entries(item, viewer=self.anna) else item.body)
        seen = self.client.get(f"/feedback/v1/admin/items/{item.pk}", headers=self.session["sam"]).content.decode()
        self.assertNotIn("/factor-removal/", seen)
        self.assertIn("a link only they get", seen)

    def test_ones_own_purchase_is_looked_at_by_a_colleague(self):
        for order in (self.bought(buyer=self.team["sam"]), self.bought(email=self.team["sam"].email)):
            answer = self.good(self.post(f"orders/{order.public_id}/refund", "sam", {"once": "0123456789", "code": self.code("sam"), "note": "Mine"}))
            self.assertEqual((answer["state"], answer["order"]["refunded"]), ("asked", "0.00"))

    def test_what_no_order_holds(self):
        order = self.bought("40.00", buyer=self.anna)
        for amount in ("1e30", "NaN", "0.001", "-5", "1e-400", "a lot"):
            self.refused(self.post(f"orders/{order.public_id}/refund", "sam", {"once": "0123456789", "amount": amount, "code": self.code("sam")}), 400, "bad_amount")
            self.factor(self.team["sam"])
        self.refused(self.post("people/open", "sam", {"from": {"kind": "reason", "reason": "a good one"}, "account": "a\0b"}), 400, "bad_request")
        self.refused(self.post("people/open", "sam", {"from": {"kind": "reason", "reason": "a good one"}, "account": "9" * 60}), 404, "no_such_account")

    def test_the_list_costs_no_query_for_each(self):
        def queries(more: int) -> int:
            for _ in range(more):
                conversations.begin(title="One question", body="b", author=self.anna, about="order:" + self.bought(buyer=self.anna).public_id)
            with CaptureQueriesContext(connection) as asked:
                answer = self.client.get("/feedback/v1/admin/items?kind=support", headers=self.session["sam"]).json()
            self.assertTrue(all(i["help"]["about"]["title"].startswith("Nord Paint, ") for i in answer["items"]))
            return len(asked)
        self.assertEqual(queries(2), queries(6))

    def test_the_storage_pages_ask_for_a_reason_too(self):
        browser = Client()
        browser.force_login(self.team["sam"])
        pages, page = "/operator/storage/accounts/", f"/operator/storage/accounts/{self.anna.pk}/"
        self.assertNotContains(browser.get(pages + "?search=example.org"), "anna@example.org")
        self.assertRedirects(browser.get(page), pages)
        self.assertEqual(browser.post(page, {"action": "stop", "why": "because"}).status_code, 302)
        self.assertEqual(storage.stopped(self.anna), "")
        for asked in ({"email": "anna@example.org", "why": ""}, {"email": "anna@example", "why": "They called"}, {"email": "", "why": "They called"}):
            self.assertRedirects(browser.post(pages, asked), pages)
        self.assertRedirects(browser.post(pages, {"email": "anna@example.org", "why": "They called"}), page)
        self.assertEqual(AuditEntry.objects.get(action="person.open").detail, {"opened_from": "reason", "message": "They called"})
        browser.post(page, {"action": "stop", "why": "because"})
        self.assertEqual(storage.stopped(self.anna), "because")
        # An operator's own account is an admin's to change, here as there.
        boss = self.team["alex"]
        browser.post(pages, {"email": boss.email, "why": "Curious"})
        browser.post(f"/operator/storage/accounts/{boss.pk}/", {"action": "stop", "why": "because"})
        self.assertEqual(storage.stopped(boss), "")
        # Who reads the audit log reads the list, and opening one from it is written down too.
        auditor = Client()
        auditor.force_login(self.team["ada"])
        self.assertContains(auditor.get(pages + "?search=example.org"), "anna@example.org")
        self.assertEqual(auditor.get(page).status_code, 200)
        self.assertEqual(AuditEntry.objects.filter(action="person.open").first().detail, {"opened_from": "storage"})

    def test_nothing_of_an_erased_person_is_left(self):
        """Written signed out with the same address, too; and what nobody wrote in for years."""
        guests = self.talk(email="anna@example.org", title="Lost my phone", body="I am Anna")
        staff.invite("anna@example.org", ["support"], self.team["alex"])
        self.team["mo"].operator_name = "Mo Miller"
        self.team["mo"].save()
        closure.erase(self.anna)
        closure.erase(self.team["mo"])
        item = Item.objects.select_related("help").get(pk=guests["id"])
        self.assertEqual((item.body, item.help.email, item.help.emptied_at is not None), ("", "", True))
        self.assertFalse(StaffInvitation.objects.exists())
        self.assertFalse(AuditEntry.objects.filter(target__contains="@").exists())
        self.assertEqual(User.objects.get(pk=self.team["mo"].pk).operator_name, "")
        old = Item.objects.get(pk=self.talk(email="ben@example.org")["id"])
        Item.objects.filter(pk=old.pk).update(updated_at=timezone.now() - dt.timedelta(days=settings.HELP_KEEP_DAYS + 1))
        self.assertEqual(conversations.maintain(), 1)
        old.refresh_from_db()
        self.assertEqual((old.body, old.status), ("", "solved"), "and it is in nobody's list of open ones")


@skipUnlessDBFeature("has_select_for_update")
class AtTheSameMomentTests(TransactionTestCase):
    """Two calls at once, where the database can lock a row."""

    def setUp(self):
        self.sam = User.objects.create_user("sam@team.example", PASSWORD, email_verified=True, is_staff=True, operator_roles=["support"])
        self.anna = User.objects.create_user("anna@example.org", PASSWORD, email_verified=True)

    def twice(self, what) -> list[str]:
        """Done by two threads at once; what was refused."""
        said, ready = [], threading.Barrier(2)

        def one():
            try:
                ready.wait(5)
                what()
            except (factor_removal.Refused, billing.BillingError, IntegrityError) as refused:
                said.append(str(refused))
            finally:
                connection.close()

        threads = [threading.Thread(target=one) for _ in range(2)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join(20)
        return said

    def test_one_operator_twice_is_not_two(self):
        TwoFactor.objects.create(user=self.anna, secret="x", enabled_at=timezone.now())

        def both():
            row = factor_removal.open_of(self.anna) or factor_removal.start(self.anna, self.sam, conversation=1)
            factor_removal.confirm(row.pk, self.sam)

        self.assertEqual(len(self.twice(both)), 2)
        self.assertEqual((FactorRemoval.objects.count(), FactorRemoval.objects.filter(confirmed_at__isnull=False).count()), (1, 0))

    def test_two_refunds_at_once_stay_under_the_limit(self):
        with override_settings(PAYMENT_PROVIDER="test", SUPPORT_REFUND_LIMIT=Decimal("50")):
            publisher = Publisher.objects.create(slug="nord", name="Nord", support_email="nord@example.org", state=Publisher.APPROVED)
            app = App.objects.create(app_id="org.nord.paint", publisher=publisher, name="Nord Paint")
            order = Order.objects.create(app=app, app_name="Nord Paint", amount=Decimal("89"), list_price=Decimal("89"), currency="EUR", provider="test", status=Order.PAID, paid_at=timezone.now())
            Payment.objects.create(order=order, kind=Payment.SALE, amount=order.amount, currency="EUR", provider_transaction="T1")
            self.twice(lambda: refunds.refund(order, self.sam, amount="40.00", note="Twice"))
            order.refresh_from_db()
            self.assertEqual((order.refunded, RefundRequest.objects.count()), (Decimal("40.00"), 1))
