"""Who opens what: the walk through every operator page and every call of the
team's, the second factor every operator needs, the Staff page, and the day
the roles came (the acceptance rules 1 to 4 of
Docs/Research/UltraAdminDesignProposal.md)."""

from __future__ import annotations

import datetime as dt
import importlib
import json
import re

from django.apps import apps
from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.http import HttpResponse
from django.test import Client, TestCase, override_settings
from django.urls import get_resolver, reverse
from django.utils import timezone

from ultrastore_portal.accounts import operators, staff, two_factor
from ultrastore_portal.accounts.models import OperatorSession, StaffInvitation, TwoFactor
from ultrastore_portal.accounts.roles import AREAS, CHANGES, PERMISSIONS, ROLES, opened, reading
from ultrastore_portal.identity.models import SignIn
from ultrastore_portal.store.models import AuditEntry
from ultrastore_portal.web.utils import ANY, operator_required

from .test_operators import PASSWORD, code_of

User = get_user_model()
NOT_FOR_OPERATORS = {"join"}   # the invitation: for the person it went to, who is none yet


def pages() -> list:
    """Every address of the operator's pages: its name, an address of it, its view."""
    found = []
    for name, entries in get_resolver().namespace_dict["operator"][1].reverse_dict.lists():
        if not isinstance(name, str):
            continue
        for possibilities, _, defaults, _ in entries:
            given = {"pk": 1, "action": "add", "app_id": "org.example.notes", "public_id": "x" * 22}
            args = {parameter: given.get(parameter, "x") for parameter in possibilities[0][1] if parameter not in defaults}
            found.append((name, reverse("operator:" + name, kwargs=args)))
    return sorted(set(found))


def view_of(address: str):
    return get_resolver().resolve(address).func


def answer_of(browser, address: str):
    """A page as it opens; one that only takes a form, with an empty one."""
    answer = browser.get(address)
    return browser.post(address) if answer.status_code == 405 else answer


@override_settings(VERIFY=True, VERIFY_KEY="k" * 43 + "=", PROMOTE=True, AFFILIATES=True)
class WalkTests(TestCase):
    """A page or a call somebody adds next year is in here by itself."""

    def setUp(self):
        cache.clear()
        self.people = {role: User.objects.create_user(f"{role}@example.org", PASSWORD, name=role, email_verified=True, is_staff=True, operator_roles=[role]) for role in ROLES}
        self.nobody = User.objects.create_user("none@example.org", PASSWORD, email_verified=True, is_staff=True)

    def test_every_page_names_its_area(self):
        found = pages()
        self.assertGreater(len(found), 40)
        for name, address in found:
            if name in NOT_FOR_OPERATORS:
                continue
            areas = getattr(view_of(address), "operator_areas", None)
            self.assertTrue(areas, f"{name} ({address}) names no area: give it one (web/utils.py, operator_required)")
            self.assertTrue(set(areas) <= {*AREAS, ANY}, (name, areas))
            change = view_of(address).operator_change
            self.assertTrue(not change or set(areas) & set(CHANGES[change]), f"{name}: {change} is not done in {areas}")

    def test_a_page_opens_for_who_reads_its_area_and_for_nobody_else(self):
        for role, person in self.people.items():
            browser = Client()
            browser.force_login(person)
            for name, address in pages():
                if name in NOT_FOR_OPERATORS:
                    continue
                areas = view_of(address).operator_areas
                may = ANY in areas or any(reading(area) in PERMISSIONS[role] for area in areas)
                with self.subTest(role=role, page=name):
                    self.assertEqual(answer_of(browser, address).status_code == 403, not may)
                    if not may:
                        self.assertEqual(browser.post(address).status_code, 403)

    def test_without_a_role_nothing_opens(self):
        self.client.force_login(self.nobody)
        for name, address in pages():
            if name not in NOT_FOR_OPERATORS:
                self.assertEqual(answer_of(self.client, address).status_code, 403, name)
        self.assertContains(self.client.get("/operator/"), "You are an operator without a role", status_code=403)
        answer = self.client.post("/v1/operators/signin", json.dumps({"email": "none@example.org", "password": PASSWORD}), content_type="application/json")
        self.assertEqual((answer.status_code, answer.json()["error"]), (403, "forbidden"))

    def test_a_program_that_forgets_the_area_does_not_start(self):
        for wrong in (lambda: operator_required()(HttpResponse), lambda: operator_required(HttpResponse), lambda: operator_required("nothing"),
                      lambda: operator_required("store", to="nothing")):
            self.assertRaises(TypeError, wrong)

    def test_the_menu_shows_what_opens(self):
        for role, person in self.people.items():
            browser = Client()
            browser.force_login(person)
            page = browser.get("/operator/").content.decode()
            menu = re.search(r'<nav class="nav nav-pills flex-column.*?</nav>', page, re.S)
            self.assertIsNotNone(menu, role)
            for address in re.findall(r'href="(/operator/[^"#]*)"', menu.group()):
                with self.subTest(role=role, link=address):
                    self.assertEqual(browser.get(address).status_code, 200)

    def test_every_call_of_the_team_asks_for_the_area(self):
        """The verifier's area has no call: a verifier's token opens none, and no token opens none."""
        session = {}
        for role in ("verifier", "auditor"):
            token, _ = operators.sign_in(None, f"{role}@example.org", PASSWORD)
            session[role] = {"Authorization": "Bearer " + token}
        calls = team_calls()
        self.assertGreater(len(calls), 20)
        for address in calls:
            for method in ("get", "post", "put", "delete"):
                with self.subTest(call=address, method=method):
                    send = getattr(self.client, method)
                    given = {} if method == "get" else {"data": "{}", "content_type": "application/json"}
                    self.assertIn(send(address, **given).status_code, (401, 405))
                    self.assertIn(send(address, headers=session["verifier"], **given).status_code, (403, 405))
                    if method != "get":   # an auditor reads, and changes nothing; two calls read by POST (api/support.py)
                        self.assertIn(send(address, headers=session["auditor"], **given).status_code, (400, 405) if address in READ_BY_POST else (403, 405))


READ_BY_POST = ("/v1/support/search", "/v1/support/people/open")


def team_calls() -> list[str]:
    """Every address of the team's JSON services but the sign-in's own."""
    found = []

    def walk(patterns, before: str) -> None:
        for entry in patterns:
            route = before + str(entry.pattern)
            if hasattr(entry, "url_patterns"):
                walk(entry.url_patterns, route)
            elif re.search(r"v1/(admin|support|storage/admin|news/admin)/|feedback/v1/admin/", route):
                found.append("/" + re.sub(r"<(\w+:)?\w+>", lambda m: {"int:": "1", "appid:": "org.example.app"}.get(m.group(1), "x" * 32), route).lstrip("/"))
    walk(get_resolver().url_patterns, "")
    return sorted(set(found))


class SecondFactorTests(TestCase):
    """Every operator needs it: fourteen days, then one page opens."""

    def setUp(self):
        cache.clear()
        self.sam = User.objects.create_user("sam@example.org", PASSWORD, name="Sam", email_verified=True, is_staff=True, operator_roles=["support"])

    def signin(self, **more):
        return self.client.post("/v1/operators/signin", json.dumps({"email": "sam@example.org", "password": PASSWORD, **more}), content_type="application/json")

    def over(self) -> None:
        User.objects.filter(pk=self.sam.pk).update(second_factor_due=timezone.localdate())

    def turn_on(self) -> None:
        two_factor.begin(self.sam)
        two_factor.turn_on(self.sam, code_of(self.sam))

    def test_the_days_count_from_becoming_an_operator(self):
        self.assertEqual(self.sam.second_factor_due, timezone.localdate() + dt.timedelta(days=14))
        dana = User.objects.create_user("dana@example.org", PASSWORD, email_verified=True)
        self.assertIsNone(dana.second_factor_due)
        dana.is_staff = True
        dana.save(update_fields=["is_staff"])
        dana.refresh_from_db()
        self.assertEqual(dana.second_factor_due, timezone.localdate() + dt.timedelta(days=14), "wherever it was said")

    def test_until_then_the_pages_say_so_and_open(self):
        self.client.force_login(self.sam)
        self.assertContains(self.client.get("/operator/"), "data-factor-due")
        self.assertEqual(self.signin().json()["operator"]["two_factor_due"], self.sam.second_factor_due.isoformat())
        self.turn_on()
        self.assertNotContains(self.client.get("/operator/"), "data-factor-due")

    def test_afterwards_nothing_opens_but_the_page_to_set_it_up(self):
        token = self.signin().json()["token"]
        self.over()
        self.client.force_login(self.sam)
        for name, address in pages():
            if name not in NOT_FOR_OPERATORS:
                answer = answer_of(self.client, address)
                self.assertContains(answer, "data-factor-missing", status_code=403, msg_prefix=name)
                self.assertContains(answer, reverse("account:two_factor"), status_code=403)
        self.assertEqual(self.client.get(reverse("account:two_factor")).status_code, 200)
        answer = self.signin()
        self.assertEqual((answer.status_code, answer.json()["error"]), (403, "two_factor_missing"))
        self.assertIn(reverse("account:two_factor"), answer.json()["error_description"])
        self.assertEqual(self.client.get("/v1/operators/me", headers={"Authorization": "Bearer " + token}).status_code, 401, "a session from before neither")
        # Django's admin site is no way around it.
        User.objects.filter(pk=self.sam.pk).update(is_superuser=True)
        self.assertEqual(self.client.get("/admin/", follow=True).status_code, 403)
        self.assertEqual(self.client.get("/admin/accounts/user/").status_code, 302)
        self.turn_on()
        self.assertEqual(self.client.get("/operator/").status_code, 200)
        self.assertEqual(self.client.get("/admin/accounts/user/").status_code, 200)
        TwoFactor.objects.update(last_step=0)
        self.assertEqual(self.signin(totp=code_of(self.sam)).status_code, 200)
        # Turned off again after the days are over: closed again at once.
        two_factor.turn_off(self.sam)
        self.assertEqual(self.client.get("/operator/").status_code, 403)


class StaffPageTests(TestCase):
    PAGE = "/operator/staff/"

    def setUp(self):
        cache.clear()
        self.alex = User.objects.create_user("alex@example.org", PASSWORD, name="Alex", email_verified=True, is_staff=True, operator_roles=["admin"])
        self.sam = User.objects.create_user("sam@example.org", PASSWORD, name="Sam", email_verified=True, is_staff=True, operator_roles=["support"])
        self.dana = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)
        self.client.force_login(self.alex)

    def do(self, who, page: str = "", **given):
        browser = Client()
        browser.force_login(who)
        with self.captureOnCommitCallbacks(execute=True):
            return browser.post(page or self.PAGE, given, follow=True)

    def roles_of(self, person) -> list[str]:
        person.refresh_from_db()
        return person.roles

    def invited(self, email: str = "dana@example.org", roles=("support", "reviewer")) -> str:
        self.do(self.alex, action="invite", email=email, roles=list(roles))
        return re.search(r"/operator/join/[^\s/]+/", mail.outbox[-1].body).group()

    def test_somebody_is_invited_and_says_yes(self):
        link = self.invited()
        self.assertEqual(mail.outbox[-1].to, ["dana@example.org"])
        self.assertIn("support, reviewer", mail.outbox[-1].body)
        self.assertContains(self.client.get(self.PAGE), "Not answered yet")
        self.assertFalse(User.objects.get(pk=self.dana.pk).is_staff, "nobody is made an operator without a yes")
        # Somebody else's account does not take it, whoever has the link.
        eve = User.objects.create_user("eve@example.org", PASSWORD, email_verified=True)
        self.assertContains(self.do(eve, link), "The invitation went to dana@example.org")
        self.assertFalse(User.objects.get(pk=eve.pk).is_staff)
        self.assertEqual(Client().get(link).status_code, 302, "signed in first")
        page = Client()
        page.force_login(self.dana)
        self.assertContains(page.get(link), "Yes, join")
        self.assertFalse(User.objects.get(pk=self.dana.pk).is_staff, "opening the link says nothing yet")
        self.do(self.dana, link)
        self.dana.refresh_from_db()
        self.assertEqual((self.dana.is_staff, self.dana.roles, self.dana.second_factor_due), (True, ["support", "reviewer"], timezone.localdate() + dt.timedelta(days=14)))
        self.assertEqual(AuditEntry.objects.filter(action="staff.join").get().detail["invited_by"], "alex@example.org")
        self.assertEqual(self.client.get(link).status_code, 404, "good once")

    def test_an_invitation_ends(self):
        link = self.invited()
        again = self.invited(roles=["analyst"])
        self.assertEqual(Client().get(link).status_code, 302)
        page = Client()
        page.force_login(self.dana)
        self.assertEqual((page.get(link).status_code, page.get(again).status_code), (404, 200), "a newer one takes its place")
        self.do(self.alex, action="withdraw", pk=StaffInvitation.objects.first().pk)
        self.assertEqual(page.get(again).status_code, 404)
        late = self.invited()
        StaffInvitation.objects.filter(accepted=None, withdrawn=None).update(created=timezone.now() - dt.timedelta(days=8))
        self.assertEqual(page.get(late).status_code, 404)
        self.assertEqual(page.get("/operator/join/nonsense/").status_code, 404)

    def test_an_invitation_is_worth_what_its_sender_may_say(self):
        link = self.invited(roles=["admin"])
        boss = User.objects.create_user("boss@example.org", PASSWORD, email_verified=True, is_staff=True, operator_roles=["admin"])
        staff.set_roles(self.alex.pk, ["support"], boss)
        self.do(self.dana, link)
        self.dana.refresh_from_db()
        self.assertFalse(self.dana.is_staff)
        self.assertEqual(staff.waiting_invitations(), [])
        staff.set_roles(self.alex.pk, ["admin"], boss)
        self.do(self.dana, link)
        self.dana.refresh_from_db()
        self.assertEqual(self.dana.roles, ["admin"])

    def test_what_an_invitation_needs(self):
        for given, says in (({"email": "dana@example.org"}, "at least one role"), ({"email": "nonsense", "roles": "support"}, "not an email address"),
                            ({"email": "dana@example.org", "roles": "emperor"}, "no such role"), ({"email": "sam@example.org", "roles": "support"}, "an operator already")):
            self.assertContains(self.do(self.alex, action="invite", **given), says)
        self.assertFalse(StaffInvitation.objects.exists() or mail.outbox)

    def test_roles_are_given_and_taken(self):
        self.do(self.alex, action="roles", pk=self.sam.pk, roles=["support", "finance"])
        self.assertEqual(self.roles_of(self.sam), ["support", "finance"])
        self.assertEqual(opened(self.sam.roles), [area for area in AREAS if area in {*opened(["support"]), *opened(["finance"])}], "what both open, and nothing more")
        self.assertEqual(AuditEntry.objects.get(action="staff.roles").detail, {"before": ["support"], "now": ["support", "finance"]})
        token, _ = operators.sign_in(None, "sam@example.org", PASSWORD)
        self.do(self.alex, action="roles", pk=self.sam.pk)
        self.sam.refresh_from_db()
        self.assertEqual((self.sam.is_staff, self.sam.roles, self.sam.second_factor_due), (False, [], None), "no role is no operator")
        self.assertIsNone(operators.operator_of(token))
        self.assertContains(self.do(self.alex, action="roles", pk=self.dana.pk, roles=["admin"]), "not an operator")

    def test_nobody_changes_their_own_and_one_admin_stays(self):
        self.assertContains(self.do(self.alex, action="roles", pk=self.alex.pk, roles=["admin", "verifier"]), "Nobody changes their own roles")
        self.assertEqual(self.roles_of(self.alex), ["admin"])
        # Two admins take it from each other: the second finds that it is no admin any more.
        self.do(self.alex, action="roles", pk=self.sam.pk, roles=["admin"])
        self.sam.refresh_from_db()
        staff.set_roles(self.sam.pk, ["support"], self.alex)
        with self.assertRaises(staff.Refused):
            staff.set_roles(self.alex.pk, ["support"], self.sam)   # as it was read before the other was done
        self.assertEqual(self.roles_of(self.alex), ["admin"])
        # Who reads the page without the role for it changes nothing.
        auditor = User.objects.create_user("ada@example.org", PASSWORD, email_verified=True, is_staff=True, operator_roles=["auditor"])
        self.assertContains(self.do(auditor, action="roles", pk=self.sam.pk, roles=["admin"]), "does not change it")
        self.assertEqual(self.roles_of(self.sam), ["support"])
        self.assertEqual(self.do(self.sam, action="roles", pk=self.sam.pk, roles=["admin"]).status_code, 403)

    def test_the_name_people_read(self):
        self.do(self.sam, "/operator/me/", action="name", name="  Sam,  ULTRA OS ")
        self.sam.refresh_from_db()
        self.assertEqual((self.sam.operator_name, self.sam.shown_to_people), ("Sam, ULTRA OS", "Sam, ULTRA OS"))
        self.assertContains(self.do(self.sam, "/operator/me/", action="name", name="sam@example.org"), "not an address")
        self.do(self.alex, f"/operator/staff/{self.sam.pk}/", action="name", name="")
        self.sam.refresh_from_db()
        self.assertEqual(self.sam.shown_to_people, "Sam")
        self.assertEqual(self.do(self.sam, f"/operator/staff/{self.alex.pk}/", action="name", name="x").status_code, 403)

    def test_where_somebody_is_signed_in_and_signing_them_out(self):
        browser = Client()
        self.assertEqual(browser.post("/account/signin/", {"username": "sam@example.org", "password": PASSWORD}).status_code, 302)
        token, _ = operators.sign_in(None, "sam@example.org", PASSWORD, application="UltraAdminSupport 0.1.0")
        again, _ = operators.sign_in(None, "sam@example.org", PASSWORD, application="UltraNewsAdmin")
        page = self.client.get(f"/operator/staff/{self.sam.pk}/")
        self.assertContains(page, "UltraAdminSupport 0.1.0")
        self.assertContains(page, "A browser")
        row = OperatorSession.objects.get(application="UltraNewsAdmin")
        self.do(self.alex, f"/operator/staff/{self.sam.pk}/", action="end", pk=row.pk)
        self.assertIsNone(operators.operator_of(again))
        self.assertIsNotNone(operators.operator_of(token))
        self.assertEqual(browser.get("/operator/").status_code, 200)
        self.do(self.alex, f"/operator/staff/{self.sam.pk}/", action="end_all")
        self.assertIsNone(operators.operator_of(token))
        self.assertEqual(browser.get("/operator/").status_code, 302, "the browser is signed out as well")
        self.assertEqual(browser.get("/account/").status_code, 302)
        self.assertFalse(SignIn.objects.filter(user=self.sam, ended=None).exists())

    def test_one_signs_oneself_out_everywhere_else(self):
        here, there = Client(), Client()
        for browser in (here, there):
            browser.post("/account/signin/", {"username": "sam@example.org", "password": PASSWORD})
        here.post("/operator/me/", {"action": "end_all"})
        self.assertEqual((here.get("/operator/").status_code, there.get("/operator/").status_code), (200, 302))


class InstallationTests(TestCase):
    """The migration that brought the roles, on accounts as they were."""

    def test_who_had_no_role_is_an_admin_after_it(self):
        step = importlib.import_module("ultrastore_portal.accounts.migrations.0006_operator_roles")

        class Row:
            def __init__(self, pk, role):
                self.pk, self.operator_role, self.operator_roles, self.second_factor_due = pk, role, [], None

            def save(self, update_fields):
                self.saved = update_fields

        rows = [Row(1, ""), Row(2, "auditor"), Row(3, "verifier")]

        class Apps:
            @staticmethod
            def get_model(app, name):
                return type("User", (), {"objects": type("Objects", (), {"filter": staticmethod(lambda **given: rows)})})

        with self.assertLogs(step.__name__, "WARNING") as said:
            step.carry_over(Apps, None)
        self.assertEqual([row.operator_roles for row in rows], [["admin"], ["auditor"], ["verifier"]])
        self.assertEqual({row.second_factor_due for row in rows}, {timezone.localdate() + dt.timedelta(days=14)})
        self.assertEqual(len(said.output), 1)
        self.assertIn("Account 1", said.output[0])
        self.assertTrue(apps.get_model("accounts", "User")._meta.get_field("operator_roles"))
