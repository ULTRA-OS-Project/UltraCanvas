"""The desk, /v1/desk/: what the team decides beside people's questions, as
UltraAdminSupport shows it. Every kind is opened by every role here, so a
kind somebody adds next year is in here by itself; what is offered is what
the role may do and the thing allows; and every label is one the
application has in its languages."""

from __future__ import annotations

import datetime as dt
import json
import re
from decimal import Decimal
from unittest import mock

from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal import desk
from ultrastore_portal.accounts import operators, totp
from ultrastore_portal.accounts.models import TwoFactor
from ultrastore_portal.accounts.roles import AREAS, CHANGES, PERMISSIONS, ROLES, reading
from ultrastore_portal.affiliates import services as affiliates
from ultrastore_portal.affiliates.models import AffiliatePayout, AffiliateReport, Commission, Sanction
from ultrastore_portal.billing import payouts
from ultrastore_portal.billing.models import Payment, Payout, VatRate
from ultrastore_portal.desk import sheets, texts
from ultrastore_portal.desk.sheets import Label
from ultrastore_portal.promote import services as promote
from ultrastore_portal.promote.models import Click, Placement, PolicyVersion
from ultrastore_portal.store import services as store
from ultrastore_portal.store.models import AuditEntry
from ultrastore_portal.verify import services as verify
from ultrastore_portal.verify.models import Case, Evidence, Organisation

from .test_affiliates import AffiliateCase
from .test_direct_ads import DirectCase
from .test_operators import PASSWORD
from .test_shops import ShopCase
from .test_verify import ENTRY, VerifyCase

User = get_user_model()
KNOWN = set(texts.every())


def labels_of(answer) -> set[str]:
    """Every label in an answer: cells, and the names that are labels wherever they are."""
    found = set()
    if isinstance(answer, dict):
        for key, value in answer.items():
            named = not {"required", "path"} & set(answer)     # a field's name is for a program, a file's what it is saved as
            if key == "detail":                              # of the audit log: the program's own words
                continue
            if isinstance(value, str) and (key == "label" or key == "name" and named):
                found.add(value)
            elif key == "columns":
                found |= set(value)
            elif key in ("intro", "hint") and isinstance(value, str):
                found.add(value)
            else:
                found |= labels_of(value)
    elif isinstance(answer, list):
        for value in answer:
            found |= labels_of(value)
    return found - {""}


class Desk:
    """An operator of every role, each signed in with a second factor."""

    def setUp(self):
        super().setUp()
        self.session, self.codes, self.team = {}, {}, {}
        for role in ROLES:
            user = User.objects.create_user(f"{role}@team.example", PASSWORD, name=role.title(), email_verified=True, is_staff=True, operator_roles=[role])
            token, _ = operators.sign_in(None, user.email, PASSWORD)
            self.codes[role] = [f"{user.pk:04d}-{n:04d}" for n in range(20)]
            TwoFactor.objects.update_or_create(user=user, defaults={"secret": totp.new_totp_secret(), "enabled_at": timezone.now(), "recovery": [totp.hash_recovery(c) for c in self.codes[role]]})
            self.session[role], self.team[role] = {"Authorization": "Bearer " + token}, user
        mail.outbox.clear()

    def good(self, answer) -> dict:
        self.assertEqual(answer.status_code, 200, answer.content[:600])
        found = answer.json()
        self.assertNotRegex(answer.content.decode(), r"<bound |<function |<class | object at 0x|<[A-Z]\w+: |<QuerySet|Decimal\(", "a program's word for a thing, not the thing")
        self.assertEqual(labels_of(found) - KNOWN, set(), "labels the application has no translation for: see desk/texts.py")
        return found

    def refused(self, answer, status: int, code: str, words: str = ""):
        self.assertEqual((answer.status_code, answer.json().get("error")), (status, code), answer.content)
        self.assertIn(words, answer.json()["error_description"])

    def ask(self, path: str, who: str = "admin", **query):
        return self.client.get("/v1/desk/" + path, query, headers=self.session[who])

    def sheet(self, path: str, who: str = "admin", **query) -> dict:
        return self.good(self.ask(path, who, **query))

    def give(self, path: str, who: str, do: str, fields: dict | None = None, **more):
        with self.captureOnCommitCallbacks(execute=True):
            return self.client.post("/v1/desk/" + path, json.dumps({"do": do, "fields": fields or {}, **more}), content_type="application/json", headers=self.session[who])

    def done(self, *args, **kwargs) -> dict:
        return self.good(self.give(*args, **kwargs))

    def acts(self, path: str, who: str = "admin") -> list[str]:
        return [act["do"] for act in self.sheet(path, who)["acts"]]

    def facts(self, found: dict) -> dict:
        """The facts of a sheet or of what was shown, by their names."""
        return {row["name"]: row for block in found.get("blocks", found if isinstance(found, list) else []) if block["type"] == "facts" for row in block["rows"]}


# ------------------------------------------------------------- who opens what

@override_settings(VERIFY=True, VERIFY_KEY="cd" * 32, PROMOTE=True, AFFILIATES=True)
class WalkTests(Desk, TestCase):
    def setUp(self):
        cache.clear()
        super().setUp()

    def test_every_kind_belongs_somewhere_and_says_what_it_is(self):
        self.assertGreater(len(desk.KINDS), 15)
        for name, of in desk.KINDS.items():
            self.assertEqual(name, of.kind)
            self.assertRegex(name, "^[a-z_]+$")
            self.assertTrue(of.areas and set(of.areas) <= set(AREAS), name)
            self.assertIsInstance(of.name, Label)

    def test_a_list_opens_for_who_reads_its_area_and_for_nobody_else(self):
        for role in ROLES:
            offered = {row["kind"] for row in self.sheet("kinds", role)["kinds"]}
            for name, of in desk.KINDS.items():
                may = any(reading(area) in PERMISSIONS[role] for area in of.areas)
                self.assertEqual(name in offered, may, (role, name))
                answer = self.ask(name, role)
                if not may:
                    self.refused(answer, 403, "forbidden")
                    self.refused(self.ask(name + "/1", role), 403, "forbidden")
                    self.refused(self.give(name, role, "anything"), 403, "forbidden")
                    self.refused(self.client.post(f"/v1/desk/{name}/1/files/1", headers=self.session[role]), 403, "forbidden")
                    continue
                found = self.good(answer)
                self.assertEqual((found["kind"], found["rows"] is not None), (name, True))
                for state in found["filters"]:
                    self.assertEqual(self.sheet(name, role, state=state["id"])["filter"], state["id"])
                allowed = {act["do"] for act in found["acts"]}
                needed = {act.do: act.needs for act in of.acts(self.team[role], None)}
                self.assertEqual(allowed, {do for do, needs in needed.items() if needs in PERMISSIONS[role]}, (role, name))

    def test_the_auditor_reads_everything_and_is_offered_nothing(self):
        for name, of in desk.KINDS.items():
            if of.areas != ("verify",):   # the verifiers' alone
                self.assertEqual(self.sheet(name, "auditor")["acts"], [], name)

    def test_what_is_needed_is_a_change_of_that_area(self):
        for role in ROLES:
            for of in desk.KINDS.values():
                for act in of.acts(self.team[role], None):
                    self.assertTrue(set(CHANGES[act.needs]) & set(of.areas) or of.kind == "affiliate_payout", (of.kind, act.do))

    def test_no_session_no_such_kind_no_such_entry(self):
        self.assertEqual(self.client.get("/v1/desk/kinds").status_code, 401)
        self.assertEqual(self.client.get("/v1/desk/publisher").status_code, 401)
        self.refused(self.ask("nothing"), 404, "no_such_kind")
        for name in desk.KINDS:
            who = "verifier" if desk.KINDS[name].areas == ("verify",) else "admin"
            for pk in ("none", "0", "9" * 30, "x" * 300, "%00", "1-1", "%F0%9F%92%A1"):
                self.assertIn(self.ask(name, who, q="a\0b").status_code, (200, 404), name)
                answer = self.ask(f"{name}/{pk}", who)
                self.assertEqual(answer.status_code, 404, (name, pk, answer.content[:200]))
        with override_settings(VERIFY=False, AFFILIATES=False):
            self.refused(self.ask("verify", "verifier"), 404, "no_such_kind")
            self.assertFalse({"affiliate", "affiliate_payout"} & {row["kind"] for row in self.sheet("kinds", "auditor")["kinds"]})
            self.assertEqual(self.sheet("kinds", "verifier")["kinds"], [])

    def test_the_application_has_every_label(self):
        """`python manage.py desk_texts` writes them; then the catalogues and their translations follow."""
        from ultrastore_portal.store.management.commands import desk_texts
        if not desk_texts.FILE.is_file():
            self.skipTest("the applications' sources are not here")
        self.assertEqual(desk_texts.source(), desk_texts.FILE.read_text(encoding="utf-8"), "run: python manage.py desk_texts")


class FieldTests(TestCase):
    def read(self, kind: str, given, **more):
        act = sheets.Act("do", Label("Do"), lambda asked: None, "publish", (sheets.Field("it", Label("It"), kind, **more),))
        return sheets.read(act, {"it": given})["it"]

    def test_what_is_filled_in(self):
        self.assertEqual(self.read("line", "  a  "), "a")
        self.assertEqual(self.read("amount", "12.50"), Decimal("12.50"))
        self.assertIsNone(self.read("amount", ""))
        self.assertEqual(self.read("day", "2027-02-28"), dt.date(2027, 2, 28))
        self.assertEqual(self.read("time", "2027-01-05T14:00:00+01:00"), dt.datetime(2027, 1, 5, 13, tzinfo=dt.timezone.utc))
        self.assertEqual(self.read("time", "2027-01-05T14:00:00Z"), dt.datetime(2027, 1, 5, 14, tzinfo=dt.timezone.utc))
        self.assertEqual([self.read("tick", given) for given in (True, "1", False, "0", "", None)], [True, True, False, False, False, False])
        self.assertEqual(self.read("choice", "b", options=(("a", Label("A")), ("b", "B"))), "b")

    def test_what_is_not_taken(self):
        for kind, given, more in (("line", "", {"required": True}), ("line", "x" * 301, {}), ("lines", "x" * 4001, {}), ("line", 7, {}), ("line", ["x"], {}), ("amount", "NaN", {}), ("amount", "1e99", {}), ("amount", "1,5", {}),
                                  ("day", "28.02.2027", {}), ("time", "tomorrow", {}), ("time", "0001-01-01T00:00:00+14:00", {}), ("tick", "maybe", {}), ("tick", False, {"required": True}), ("choice", "c", {"options": (("a", "A"),)}), ("line", "a\0b", {})):
            with self.assertRaises(sheets.Refused, msg=(kind, given)):
                self.read(kind, given, **more)
        act = sheets.Act("do", Label("Do"), lambda asked: None, "publish")
        for given in ({"more": "x"}, [], "x"):
            with self.assertRaises(sheets.Refused):
                sheets.read(act, given)


# ------------------------------------------------------------------ the store

class StoreTests(Desk, ShopCase):
    def test_a_publisher_is_decided_on(self):
        person = User.objects.create_user("new@example.org", PASSWORD, name="Nora", email_verified=True)
        store.apply_for_publisher(person, store.Publisher(slug="nora", name="Nora's", support_email="new@example.org", website="https://nora.example", description="I make things."))
        listed = self.sheet("publisher", "reviewer")
        self.assertEqual([(row["id"], row["title"]) for row in listed["rows"]], [("nora", {"text": "Nora's"})])
        self.assertEqual(self.sheet("publisher", "reviewer", state="", q="NORA")["total"], 1)
        page = self.sheet("publisher/nora", "reviewer")
        self.assertEqual(self.facts(page)["Website"]["link"], "https://nora.example")
        self.assertEqual([act["do"] for act in page["acts"]], ["approve", "reject"])
        for role in ("support", "moderator", "auditor", "programmes"):
            self.assertEqual(self.acts("publisher/nora", role), [], role)
            self.refused(self.give("publisher/nora", role, "approve"), 409, "not_offered")
        self.refused(self.give("publisher/nora", "reviewer", "reject"), 400, "missing")
        self.refused(self.give("publisher/nora", "reviewer", "suspend", {"message": "x"}), 409, "not_offered")
        self.assertEqual(self.done("publisher/nora", "reviewer", "approve", {"message": "Welcome."})["said"], {"label": "Decided. The publisher reads it by mail."})
        self.assertIn("Welcome.", mail.outbox[-1].body)
        self.assertEqual(AuditEntry.objects.filter(action="publisher.approve").order_by("pk").last().actor_name, "reviewer@team.example")
        self.assertEqual(self.acts("publisher/nora", "reviewer"), ["suspend"])
        self.done("publisher/nora", "reviewer", "suspend", {"message": "Spam."})
        self.assertEqual(self.acts("publisher/nora", "reviewer"), ["reinstate"])

    def test_a_release_is_looked_at_tried_and_published(self):
        app = self.make_app(self.acme, homepage="https://acme.example")
        release = self.make_release(app, publish=False)
        store.submit_release(release, self.acme.members.first().user)
        row, = self.sheet("release", "reviewer")["rows"]
        page = self.sheet(f"release/{row['id']}", "reviewer")
        self.assertEqual((page["title"], page["acts"][0]["tone"], [act["do"] for act in page["acts"]]), ({"text": "MyApp 1.0.0"}, "main", ["approve", "changes", "reject"]))
        build = next(block for block in page["blocks"] if block["type"] == "files")["files"][0]
        answer = self.client.get("/v1/desk/" + build["path"], headers=self.session["reviewer"])
        self.assertEqual((answer.status_code, answer["Cache-Control"], b"".join(answer.streaming_content)[:2]), (200, "no-store", b"PK"))
        self.assertEqual(self.client.get("/v1/desk/" + build["path"], headers=self.session["finance"]).status_code, 403)
        self.refused(self.ask(f"release/{release.pk}/files/999", "reviewer"), 404, "no_such_file")
        self.refused(self.give(f"release/{release.pk}", "reviewer", "changes"), 400, "missing")
        self.done(f"release/{release.pk}", "reviewer", "approve")
        self.assertIn("org.acme.myapp", json.dumps(self.catalog()))
        self.assertEqual(self.acts(f"release/{release.pk}", "reviewer"), [])
        self.assertEqual(self.done("release", "reviewer", "publish")["said"], {"label": "Nothing changed: the catalog stands."})
        self.refused(self.give("release", "support", "publish"), 409, "not_offered")

    def test_a_product_waits_and_what_the_merchant_changes_is_looked_at_again(self):
        self.assertEqual([act["do"] for act in self.sheet("product", "reviewer")["acts"]], ["review_off"])
        lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", publish=False, genre="home", creator="Nordlicht", stock=9)
        from ultrastore_portal.shops import services as shops
        self.assertEqual(shops.publish(lamp, None), [])
        row, = self.sheet("product", "reviewer")["rows"]
        page = self.sheet(f"product/{row['id']}", "reviewer")
        self.assertTrue(page["version"])
        lamp.app.summary = "Another lamp"
        lamp.app.save()
        self.refused(self.give("product/org.acme.lamp", "reviewer", "release", version=page["version"]), 400, "invalid")
        page = self.sheet("product/org.acme.lamp", "reviewer")
        seen = self.facts(page)
        self.assertEqual((seen["Price"]["amount"], seen["Price"]["currency"], seen["Delivery"], seen["Condition"], seen["Age"]),
                         ("40.00", "EUR", {"name": "Delivery", "label": "Free"}, {"name": "Condition", "label": "New"}, {"name": "Age", "label": "Everyone"}))
        self.done("product/org.acme.lamp", "reviewer", "release", version=page["version"])
        self.assertEqual(self.acts("product/org.acme.lamp", "reviewer"), [])
        self.assertEqual(self.sheet("product", "reviewer")["total"], 0)
        self.assertEqual(self.sheet("product", "reviewer", state="")["total"], 1)
        self.done("product", "reviewer", "review_off")
        self.assertEqual([act["do"] for act in self.sheet("product", "reviewer")["acts"]], ["review_on"])

    def test_each_sort_of_product_has_its_page(self):
        for count, (sort, facts) in enumerate((("offer", {"min_order": 10, "lead_time_days": 3, "origin_country": "DE"}), ("album", {}), ("ebook", {}), ("video", {})), 1):
            self.make_product(self.acme, sort, f"org.acme.p{count}", f"Thing {count}", "5.00", publish=False, creator="A", **facts)
            self.sheet(f"product/org.acme.p{count}", "reviewer")

    def test_an_app_is_picked_and_taken_out(self):
        app = self.make_app(self.acme)
        self.make_release(app)
        self.assertEqual(self.acts("app/org.acme.myapp", "reviewer"), ["feature"])
        self.assertEqual(self.acts("app/org.acme.myapp", "support"), ["suspend"])
        self.assertEqual(self.acts("app/org.acme.myapp", "admin"), ["feature", "suspend"])
        self.done("app/org.acme.myapp", "reviewer", "feature")
        self.assertEqual(self.sheet("app", "reviewer", state="featured")["total"], 1)
        self.refused(self.give("app/org.acme.myapp", "support", "suspend"), 400, "missing")
        self.done("app/org.acme.myapp", "support", "suspend", {"reason": "It is a copy."})
        self.assertNotIn("org.acme.myapp", json.dumps(self.catalog()))
        self.assertEqual(self.acts("app/org.acme.myapp", "support"), ["reinstate"])
        self.done("app/org.acme.myapp", "support", "reinstate")
        self.assertIn("org.acme.myapp", json.dumps(self.catalog()))


# ------------------------------------------------- affiliates, their money

class MoneyTests(Desk, AffiliateCase):
    def test_an_applicant_is_taken_in(self):
        ben = self.affiliate("ben", active=False)
        self.assertEqual([row["title"] for row in self.sheet("affiliate", "programmes")["rows"]], [{"text": "ben"}])
        given = {"id_name": "Ben Example", "id_birth_date": "1980-01-02", "id_document": "passport", "id_country": "de", "phone_confirmed": "1"}
        self.refused(self.give(f"affiliate/{ben.pk}", "programmes", "activate", {**given, "id_country": "Germany"}), 400, "invalid")
        self.refused(self.give(f"affiliate/{ben.pk}", "programmes", "activate", {**given, "id_country": "1x"}), 400, "invalid", "two letters")
        self.refused(self.give(f"affiliate/{ben.pk}", "programmes", "activate", {**given, "id_document": "library card"}), 400, "invalid")
        self.refused(self.give(f"affiliate/{ben.pk}", "finance", "activate", given), 409, "not_offered")
        self.done(f"affiliate/{ben.pk}", "programmes", "activate", given)
        ben.refresh_from_db()
        self.assertEqual((ben.state, ben.id_country), ("active", "DE"))

    def test_a_block_a_lift_a_ban_and_its_money(self):
        self.follow()
        self.buy()
        anna = f"affiliate/{self.anna.pk}"
        rule = {"rule": "4.2", "facts": "Bids on a merchant's name."}
        self.done(anna, "programmes", "sanction", {"kind": "block", "until": (timezone.localdate() + dt.timedelta(days=9)).isoformat(), **rule})
        self.assertEqual(self.acts(anna, "programmes"), ["lift", "sanction"])
        self.done(anna, "programmes", "lift", {"note": "They stopped."})
        self.done(anna, "programmes", "sanction", {"kind": "ban", **rule})
        self.assertEqual(self.acts(anna, "programmes"), ["settle"])
        self.done(anna, "programmes", "settle", {"approved": "pay"})
        self.assertEqual(Commission.objects.get().state, "forfeited")
        self.assertEqual(self.acts(anna, "programmes"), [])
        self.assertEqual(Sanction.objects.count(), 3)
        self.sheet(anna, "auditor")

    def test_a_merchants_report_is_closed_with_what_was_found(self):
        report = AffiliateReport.objects.create(publisher=self.publisher, affiliate=self.anna, what="Spam.", evidence="https://spam.example")
        path = f"affiliate_report/{report.pk}"
        self.assertEqual(self.facts(self.sheet(path, "programmes"))["Affiliate"]["open"], {"kind": "affiliate", "id": str(self.anna.pk)})
        self.refused(self.give(path, "programmes", "close", {"outcome": "  "}), 400, "missing")
        self.done(path, "programmes", "close", {"outcome": "Talked to them."})
        self.assertEqual(self.acts(path, "programmes"), [])

    def test_the_superaffiliates_share(self):
        ben = self.affiliate("ben", recruiter="anna")
        path = f"affiliate/{ben.pk}"
        self.assertIn("super", self.acts(path, "programmes"))
        for wrong in ("51", "-1", "1.234"):
            self.refused(self.give(path, "programmes", "super", {"super_percent": wrong}), 400, "invalid")
        self.done(path, "programmes", "super", {"super_percent": "7.5"})
        ben.refresh_from_db()
        self.assertEqual(ben.super_percent, Decimal("7.50"))
        self.done(path, "programmes", "super")
        ben.refresh_from_db()
        self.assertIsNone(ben.super_percent)

    def test_affiliates_are_paid(self):
        self.follow()
        self.buy()
        self.approve()
        until = timezone.localdate().isoformat()
        self.assertEqual(self.sheet("affiliate_payout", "programmes")["acts"], [])      # reads it, and pays nothing
        self.done("affiliate_payout", "finance", "make", {"until": until})
        payout = AffiliatePayout.objects.get()
        path = f"affiliate_payout/{payout.pk}"
        page = self.sheet(path, "finance")
        self.assertEqual(self.facts(page)["To pay"], {"name": "To pay", "amount": "1.00", "currency": "EUR"})
        answer = self.ask(f"{path}/files/csv", "finance")
        self.assertEqual((answer.status_code, answer["Content-Type"]), (200, "text/csv; charset=utf-8"))
        self.refused(self.give(path, "finance", "paid"), 400, "missing")
        self.done(path, "finance", "paid", {"reference": "SEPA 1", "note": "January"})
        self.assertEqual((self.acts(path, "finance"), AffiliatePayout.objects.get().reference), ([], "SEPA 1"))
        self.refused(self.give(path, "finance", "paid", {"reference": "SEPA 2"}), 409, "not_offered")
        self.assertEqual(self.sheet(f"affiliate/{self.anna.pk}", "finance")["acts"], [])

    def test_through_skrill_only_with_the_second_factor_again(self):
        self.follow()
        self.buy()
        self.approve()
        affiliates.build(timezone.localdate(), self.operator)
        path = f"affiliate_payout/{AffiliatePayout.objects.get().pk}"
        with mock.patch.object(affiliates, "can_pay_through_skrill", return_value=True), mock.patch.object(affiliates, "pay_through_skrill") as pay:
            self.assertEqual([(act["do"], act["code"]) for act in self.sheet(path, "finance")["acts"]], [("skrill", True), ("paid", False)])
            self.assertEqual(self.give(path, "finance", "skrill").status_code, 401)
            self.assertEqual(self.give(path, "finance", "skrill", code="wrong").status_code, 401)
            pay.assert_not_called()
            self.done(path, "finance", "skrill", code=self.codes["finance"].pop())
            pay.assert_called_once()

    def test_publishers_are_paid(self):
        self.buy()
        Payment.objects.update(at=timezone.now() - dt.timedelta(days=90))
        made = self.done("payout", "finance", "make", {"until": timezone.localdate().isoformat()})
        self.assertIn("1 payout(s) made", made["said"]["text"])
        path = f"payout/{Payout.objects.get().pk}"
        page = self.sheet(path, "finance")
        self.assertEqual(self.facts(page)["Publisher"]["open"], {"kind": "publisher", "id": "acme"})
        self.assertTrue(next(block for block in page["blocks"] if block["type"] == "table")["rows"])
        self.assertEqual((self.acts(path, "admin"), self.acts(path, "auditor")), (["paid"], []))
        self.done(path, "finance", "paid", {"reference": "SEPA 9"})
        self.assertEqual(Payout.objects.get().paid_by, self.team["finance"])
        with self.assertRaises(payouts.PayoutError):
            payouts.mark_paid(Payout.objects.get(), self.operator, "again")

    def test_tax(self):
        today = timezone.localdate()
        given = {"country": "el", "percent": "24", "valid_from": today.isoformat()}
        self.refused(self.give("tax", "finance", "rate", {**given, "percent": "100"}), 400, "invalid")
        self.refused(self.give("tax", "finance", "rate", {**given, "country": "X"}), 400, "invalid")
        self.done("tax", "finance", "rate", given)
        self.assertEqual(VatRate.objects.get(country="GR", valid_from=today).percent, Decimal("24"))
        self.assertEqual(AuditEntry.objects.filter(action="tax.rate").order_by("pk").last().actor_name, "finance@team.example")
        self.buy()
        rows = self.sheet("tax", "finance")["rows"]
        self.assertEqual(len(rows), 12)
        self.assertEqual(rows[0]["id"], f"{today.year}-{(today.month + 2) // 3}")
        self.sheet(f"tax/{rows[0]['id']}", "finance")
        self.assertIn(b"country,percent", self.ask(f"tax/{rows[0]['id']}/files/csv", "finance").content)
        for wrong in ("2027-5", "2027-0", "20-1", "abcd-1", "9999-1"):
            self.assertEqual(self.ask(f"tax/{wrong}", "finance").status_code, 404)

    def test_the_audit_log(self):
        for role in ("support", "reviewer", "programmes", "verifier"):
            self.refused(self.ask("audit", role), 403, "forbidden")
        everything = self.sheet("audit", "auditor", limit="100")
        self.assertEqual(everything["total"], AuditEntry.objects.count())
        self.assertLess(self.sheet("audit", "auditor", state="programmes")["total"], everything["total"])
        self.assertTrue(self.sheet("audit", "finance", q="operator@example.org")["rows"])
        for row in everything["rows"]:
            self.sheet(f"audit/{row['id']}", "auditor")
        first, second = self.sheet("audit", "auditor", limit="1"), self.sheet("audit", "auditor", limit="1", offset="1")
        self.assertNotEqual(first["rows"], second["rows"])


# -------------------------------------------------------------- advertising

class AdTests(Desk, DirectCase):
    def test_a_direct_ad_is_confirmed_as_it_was_looked_at(self):
        ad = self.send()
        row, = self.sheet("ad", "programmes")["rows"]
        page = self.sheet(f"ad/{row['id']}", "programmes")
        self.assertEqual([act["do"] for act in page["acts"]], ["confirm", "change", "refuse"])
        self.assertTrue(next(block for block in page["blocks"] if block["type"] == "pictures")["pictures"][0]["url"].startswith("https://"))
        self.assertEqual(self.acts(f"ad/{row['id']}", "finance"), [])
        self.change(ad, headline="Posters in one day")
        self.refused(self.give(f"ad/{row['id']}", "programmes", "confirm", version=page["version"]), 400, "invalid", "changed")
        self.refused(self.give(f"ad/{row['id']}", "programmes", "refuse", version=page["version"]), 400, "missing")
        self.done(f"ad/{row['id']}", "programmes", "confirm", version=self.sheet(f"ad/{row['id']}", "programmes")["version"])
        ad.refresh_from_db()
        self.assertEqual((ad.state, ad.decided_by), ("confirmed", self.team["programmes"]))
        self.assertEqual(self.acts(f"ad/{row['id']}", "programmes"), [])
        self.assertEqual((self.sheet("ad", "programmes")["total"], self.sheet("ad", "programmes", state="decided")["total"]), (0, 1))

    def test_an_apps_own_campaign_has_no_look(self):
        campaign = self.campaign(self.editor)
        self.refused(self.ask(f"ad/{campaign.pk}", "programmes"), 404, "not_found")
        self.sheet(f"campaign/{campaign.pk}", "programmes")

    def test_a_campaign_is_stopped_credited_and_given_a_voucher(self):
        campaign = self.campaign(self.editor)
        path = f"campaign/{campaign.pk}"
        self.fund(self.acme)
        click = Click.objects.create(jti="a" * 32, campaign=campaign, placement=Placement.objects.get(key="store-home"), price=Decimal("0.40"))
        other = Click.objects.create(jti="b" * 32, campaign=self.campaign(self.rival), placement=Placement.objects.get(key="store-home"), price=Decimal("0.40"))
        self.assertEqual(self.acts(path, "programmes"), ["stop", "credit", "voucher"])
        self.refused(self.give(path, "programmes", "credit", {"click": str(other.pk)}), 400, "invalid")
        before = self.balance(self.acme)
        self.done(path, "programmes", "credit", {"click": str(click.pk)})
        self.assertEqual(self.balance(self.acme) - before, Decimal("0.40"))
        self.assertEqual(self.acts(path, "programmes"), ["stop", "voucher"])
        for wrong in ("0", "-5", "10001", "1.234"):
            self.refused(self.give(path, "programmes", "voucher", {"amount": wrong}), 400, "invalid")
        self.done(path, "programmes", "voucher", {"amount": "5"})
        self.done("campaign", "programmes", "voucher", {"publisher": "acme", "amount": "5", "note": "Sorry"})
        for where, fields in ((path, {"amount": "5"}), ("campaign", {"publisher": "acme", "amount": "5.00", "note": "Sorry"})):    # its answer was lost, and it is pressed again
            self.refused(self.give(where, "programmes", "voucher", fields), 409, "already_made")
        self.refused(self.give("campaign", "programmes", "voucher", {"publisher": "nobody", "amount": "5"}), 400, "invalid")
        self.assertEqual(self.balance(self.acme) - before, Decimal("10.40"))
        self.refused(self.give(path, "programmes", "stop"), 400, "missing")
        self.done(path, "programmes", "stop", {"reason": "It shows a rating."})
        self.assertEqual(self.sheet("campaign", "programmes", state="stopped")["total"], 1)
        self.done(path, "programmes", "release")
        campaign.refresh_from_db()
        self.assertFalse(campaign.stopped)

    def test_places_policy_and_settings(self):
        self.done("placement", "programmes", "open", {"area": "market"})
        self.refused(self.give("placement", "programmes", "open", {"area": "market"}), 400, "invalid")
        self.assertEqual(Placement.objects.get(key="market-home").state, Placement.OPEN)
        self.refused(self.give("placement/market-home", "programmes", "save", {"slots": "99", "floor": "0.10", "state": "open"}), 400, "invalid")
        self.done("placement/market-home", "programmes", "save", {"slots": "3", "floor": "0.25", "state": "closed"})
        row = Placement.objects.get(key="market-home")
        self.assertEqual((row.slots, row.floor, row.state), (3, Decimal("0.25"), "closed"))
        self.assertNotIn("state", [field["name"] for field in self.sheet("placement/games-search", "programmes")["acts"][0]["fields"]])      # no page shows it: there is nothing to open
        prepared = self.sheet("ad_policy", "programmes")["acts"][0]["fields"][0]["value"]
        self.assertGreater(len(prepared), 200)
        self.done("ad_policy", "programmes", "put", {"text": prepared})
        self.assertEqual(PolicyVersion.current().version, 1)
        self.refused(self.give("ad_policy", "programmes", "put", {"text": prepared + " And more."}), 400, "missing")
        self.done("ad_policy", "programmes", "put", {"text": prepared + " And more.", "changes": "A sentence."})
        self.sheet("ad_policy/2", "auditor")
        self.assertEqual({row["id"] for row in self.sheet("ad_setting", "programmes")["rows"]}, set(promote.DEFAULTS))
        self.refused(self.give("ad_setting/new_days", "programmes", "save", {"value": "many"}), 400, "invalid")
        self.done("ad_setting/new_days", "programmes", "save", {"value": "14"})
        self.assertEqual(promote.setting("new_days"), "14")


# -------------------------------------------------------- UltraVerify's checks

class CheckTests(Desk, VerifyCase):
    """What a verifier does with a case, from the entry to the confirmation,
    and that no sheet has a person's name in it."""

    SEALED = ("Dana Beispiel", "Beispiel", "1980-05-17", "The entry names them", "Named as director")

    def case(self, **more) -> Case:
        return VerifyCase.ask(self, **more)   # ask() is the desk's here

    def ready(self, **more) -> Case:
        case = self.case(**more)
        verify.record_entry(case, self.vera, **{**ENTRY, "said": "Named as director: Dana Beispiel"})
        verify.enter_code(case, self.dana, self.letter(case))
        self.meet(case)
        verify.decide_acting(case, self.vera, "register", "The entry names them: Dana Beispiel")
        case.refresh_from_db()
        return case

    def test_only_a_verifier_opens_it_and_no_page_has_a_name(self):
        case = self.ready()
        for role in ROLES:
            if role != "verifier":
                self.refused(self.ask(f"verify/{case.public_id}", role), 403, "forbidden")
                self.refused(self.give(f"verify/{case.public_id}", role, "open_person"), 403, "forbidden")
        said = "".join(json.dumps(self.sheet(path, "verifier")) for path in (f"verify/{case.public_id}", "verify", f"organisation/{case.organisation.public_id}", "organisation"))
        for secret in self.SEALED:
            self.assertNotIn(secret, said)
        self.assertFalse(AuditEntry.objects.filter(action__startswith="verify.open").exists())

    def test_a_verifier_without_the_second_factor_decides_nothing(self):
        case = self.case()
        TwoFactor.objects.filter(user=self.team["verifier"]).delete()
        self.assertEqual(self.acts(f"verify/{case.public_id}", "verifier"), [])
        self.refused(self.give(f"verify/{case.public_id}", "verifier", "refuse", {"text": "No"}), 409, "not_offered")

    def test_from_the_entry_to_the_confirmation(self):
        case = self.case()
        path = f"verify/{case.public_id}"
        self.assertEqual(self.sheet("verify", "verifier")["rows"][0]["id"], case.public_id)
        page = self.sheet(path, "verifier")
        self.assertIn("record", [act["do"] for act in page["acts"]])
        self.assertNotIn("confirm", [act["do"] for act in page["acts"]])
        self.assertNotIn("letter", [act["do"] for act in page["acts"]])
        entry = {"register": "Amtsgericht Bochum", "number": "HRB 12345", "name": "Nordfertigung GmbH", "address": "Werkstr. 1\n44787 Bochum\nDeutschland", "said": "Named as director: Dana Beispiel", "link": "nonsense here"}
        self.refused(self.give(path, "verifier", "record", entry), 400, "invalid", "Link")
        self.done(path, "verifier", "record", {**entry, "link": ""})
        printed = self.done(path, "verifier", "letter")["letter"]
        self.assertEqual((printed["language"], printed["address"], printed["sender"], printed["sender_address"]),
                         ("de", "Nordfertigung GmbH\n" + entry["address"], "ULTRA OS Development GmbH", "Teststrasse 1, 10115 Berlin"))
        self.assertRegex(printed["code"], r"^[A-Z0-9]{4}-[A-Z0-9]{3}-[A-Z0-9]{3}$")
        self.assertEqual(len({len(row) for row in printed["modules"]} | {len(printed["modules"])}), 1)
        self.assertNotIn(printed["code"], json.dumps(self.sheet(path, "verifier")))                                      # it is on the paper and nowhere else
        self.assertNotIn(printed["code"], json.dumps(list(AuditEntry.objects.values("detail"))))
        verify.enter_code(case, self.dana, printed["code"])
        verify.ask_for_call(case, self.dana, "Tomorrow at ten")
        at = timezone.now() + dt.timedelta(days=1)
        self.refused(self.give(path, "verifier", "set_call", {"at": at.isoformat(), "link": "http://call.example/x"}), 400, "invalid")
        self.done(path, "verifier", "set_call", {"at": at.isoformat(), "link": "https://call.example/x"})
        self.assertLess(abs(case.calls.get().at - at), dt.timedelta(minutes=1))
        person = {"first": "Dana", "surname": "Beispiel", "birthday": "1980-05-17", "document": "passport", "country": "DE", "expires": (timezone.localdate() + dt.timedelta(days=900)).isoformat(), "seen": "1"}
        self.refused(self.give(path, "verifier", "held", {**person, "seen": ""}), 400, "missing")
        self.refused(self.give(path, "verifier", "held", {**person, "expires": "2020-01-01"}), 400, "invalid", "no longer valid")
        self.refused(self.give(path, "verifier", "held", {**person, "number": "C01X"}), 400, "bad_request")          # there is no field for it
        self.done(path, "verifier", "held", person)
        self.done(path, "verifier", "acts", {"basis": "register", "note": "The entry names them: Dana Beispiel"})
        self.assertEqual(self.acts(path, "verifier")[0], "confirm")
        self.done(path, "verifier", "confirm")
        case.refresh_from_db()
        self.assertEqual((case.state, self.acts(path, "verifier")), (Case.CONFIRMED, []))
        where = f"organisation/{case.organisation.public_id}"
        self.assertEqual(self.sheet("organisation", "verifier", q="nord")["rows"][0]["id"], case.organisation.public_id)
        self.refused(self.ask(where, "auditor"), 403, "forbidden")
        self.done(where, "verifier", "withdraw", {"text": "It was dissolved."})
        self.assertIsNone(Organisation.objects.get().confirmed)

    def test_what_is_sealed_is_opened_once_and_written_down(self):
        case = self.ready()
        path = f"verify/{case.public_id}"
        opened = self.done(path, "verifier", "open_person")
        self.assertEqual({row["name"]: row["text"] for row in opened["shown"][0]["rows"]}, {"Name": "Dana Beispiel", "Date of birth": "1980-05-17"})
        noted = self.done(path, "verifier", "open_notes")
        self.assertIn("Named as director", json.dumps(noted["shown"]))
        self.assertEqual(list(AuditEntry.objects.filter(action__startswith="verify.open").order_by("pk").values_list("action", "actor_name")), [("verify.open", "verifier@team.example"), ("verify.open_notes", "verifier@team.example")])
        with override_settings(VERIFY_KEY="ab" * 32):                                                                 # another key opens nothing, and the try stays written down
            self.assertEqual(self.done(path, "verifier", "open_person")["shown"], [])
        self.assertEqual(AuditEntry.objects.filter(action="verify.open").count(), 2)

    def test_a_paper_is_handed_out_by_a_call_that_writes_it_down(self):
        from django.core.files.uploadedfile import SimpleUploadedFile
        case = self.case(how="authority")
        with self.committed():
            verify.send_paper(case, self.dana, SimpleUploadedFile("a.pdf", b"%PDF-1.4 secret paper", content_type="application/pdf"))
        page = self.sheet(f"verify/{case.public_id}", "verifier")
        paper = next(block for block in page["blocks"] if block["type"] == "files")["files"][0]
        self.assertTrue(paper["logged"])
        self.refused(self.client.get("/v1/desk/" + paper["path"], headers=self.session["verifier"]), 405, "logged")
        self.assertFalse(AuditEntry.objects.filter(action="verify.open_paper").exists())
        answer = self.client.post("/v1/desk/" + paper["path"], headers=self.session["verifier"])
        self.assertEqual((answer.status_code, answer.content, answer["Cache-Control"]), (200, b"%PDF-1.4 secret paper", "no-store"))
        self.assertEqual(AuditEntry.objects.get(action="verify.open_paper").actor_name, "verifier@team.example")
        self.refused(self.client.post("/v1/desk/" + paper["path"], headers=self.session["auditor"]), 403, "forbidden")
        with override_settings(VERIFY_KEY="ab" * 32):
            self.assertEqual(self.client.post("/v1/desk/" + paper["path"], headers=self.session["verifier"]).status_code, 409)
        with mock.patch.object(verify, "why_not", return_value="Not now."):
            hidden = next(block for block in self.sheet(f"verify/{case.public_id}", "verifier")["blocks"] if block["type"] == "files")["files"][0]
            self.assertEqual((hidden["path"], hidden["name"]), ("", ""))
            self.refused(self.client.post("/v1/desk/" + paper["path"], headers=self.session["verifier"]), 400, "invalid", "Not now.")
        self.assertEqual(Evidence.objects.count(), 1)

    def test_a_refusal_the_reply_and_another_operator(self):
        case = self.case()
        path = f"verify/{case.public_id}"
        self.done(path, "verifier", "ask", {"text": "Which court?"})
        self.assertEqual([row["id"] for row in self.sheet("verify", "verifier", state="applicant")["rows"]], [case.public_id])
        with self.committed():
            verify.answer_question(case, self.dana, "Bochum")
        self.done(path, "verifier", "refuse", {"text": "There is no such entry."})
        self.assertEqual(self.acts(path, "verifier"), [])
        with self.committed():
            verify.reply(case, self.dana, "There is: HRB 12345")
        self.assertEqual(self.acts(path, "verifier"), ["resume", "refuse"])
        self.refused(self.give(path, "verifier", "resume", {"text": "Go on"}), 400, "invalid")                         # whoever refused does not decide on the reply
        self.assertRegex(json.dumps(self.sheet("verify", "verifier", state="operator")), re.escape(case.public_id))

    def test_a_person_alone_by_a_picture(self):
        with self.committed():
            case = verify.ask_for_identity(self.dana, way=Case.PICTURE)
        page = self.sheet(f"verify/{case.public_id}", "verifier")
        self.assertEqual(page["title"], {"label": "A person's identity"})
        self.assertNotIn("looked", [act["do"] for act in page["acts"]])
