"""The operator's staff: the roles on the operator's pages, the second
factor of an account at the sign-in page, and the team's applications
signing an operator in (accounts/roles.py, two_factor.py, operators.py;
api/operators.py)."""

from __future__ import annotations

import datetime as dt
import json
import re
import time

from django.contrib.auth import get_user_model
from django.core.cache import cache
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure, operators, totp, two_factor
from ultrastore_portal.accounts.models import OperatorSession, TwoFactor
from ultrastore_portal.accounts.roles import CHANGES, PERMISSIONS, ROLES, allowed, permissions_of, reading
from ultrastore_portal.store import services
from ultrastore_portal.store.models import AuditEntry, Publisher, TermsVersion

User = get_user_model()
PASSWORD = "a long enough password"
STORE = "https://store.example"


def code_of(user, shift: int = 0) -> str:
    """What the authenticator app of this account shows (`shift` steps from now)."""
    return totp.totp_code(TwoFactor.objects.get(user=user).secret, time.time() + shift * 30)


class OperatorsCase(TestCase):
    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL="", OPERATOR_SESSION_HOURS=12)
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.alex = User.objects.create_superuser("alex@example.org", PASSWORD, name="Alex")
        self.rita = User.objects.create_user("rita@example.org", PASSWORD, name="Rita", email_verified=True, is_staff=True, operator_roles=["reviewer"])
        self.sam = User.objects.create_user("sam@example.org", PASSWORD, name="Sam", email_verified=True, is_staff=True, operator_roles=["support"])
        self.ada = User.objects.create_user("ada@example.org", PASSWORD, name="Ada", email_verified=True, is_staff=True, operator_roles=["auditor"])
        self.dana = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)
        TermsVersion.objects.create(version=1, text="Be good.")

    # -- helpers ---------------------------------------------------------
    def signin(self, email: str, password: str = PASSWORD, **more):
        return self.client.post("/v1/operators/signin", json.dumps({"email": email, "password": password, **more}), content_type="application/json")

    def bearer(self, email: str) -> dict:
        return {"Authorization": "Bearer " + self.signin(email).json()["token"]}

    def refused(self, answer, status: int, code: str) -> None:
        self.assertEqual((answer.status_code, answer.json().get("error")), (status, code), answer.content)

    def browser(self, email: str):
        self.client.logout()
        return self.client.post("/account/signin/", {"username": email, "password": PASSWORD})

    def turn_on(self, user) -> list[str]:
        two_factor.begin(user)
        return two_factor.turn_on(user, code_of(user))

    # -- the roles ---------------------------------------------------------
    def test_the_roles_and_what_each_may_change(self):
        self.assertEqual(ROLES, ("admin", "support", "moderator", "reviewer", "programmes", "finance", "analyst", "verifier", "auditor"))
        self.assertTrue(all(PERMISSIONS[role] <= PERMISSIONS["admin"] for role in ROLES if role != "verifier"))
        # An auditor and an analyst change nothing; whoever changes something reads the area it is in.
        self.assertEqual({role for role in ROLES if not PERMISSIONS[role] & set(CHANGES)}, {"auditor", "analyst"})
        for role in ROLES:
            for change in PERMISSIONS[role] & set(CHANGES):
                self.assertTrue(any(reading(area) in PERMISSIONS[role] for area in CHANGES[change]), (role, change))
        # UltraVerify's checks are the verifier's and nobody else's, an admin's neither (tests/test_verify.py, SealedTests).
        self.assertEqual([role for role in ROLES if allowed(role, "verify.decide")], ["verifier"])
        self.assertEqual(PERMISSIONS["verifier"], frozenset({"verify.decide"}))
        self.assertTrue(allowed("reviewer", "review.decide") and not allowed("support", "review.decide"))
        self.assertTrue(allowed("support", "reports.handle") and not allowed("reviewer", "reports.handle"))
        self.assertFalse(allowed("nobody", "publish") or allowed("", "publish") or allowed([], "publish"))
        # Several roles are what each of them is, and nothing more.
        self.assertEqual(permissions_of(["reviewer", "finance"]), PERMISSIONS["reviewer"] | PERMISSIONS["finance"])
        # An operator with no role named opens nothing; somebody who is no operator has none.
        self.assertEqual((self.alex.roles, self.rita.roles, self.dana.roles), (["admin"], ["reviewer"], []))
        self.dana.operator_roles = ["admin"]
        self.assertEqual((self.dana.role, self.dana.permissions), ("", frozenset()), "a role says nothing without is_staff")
        self.rita.is_active = False
        self.assertEqual(self.rita.role, "")

    def test_the_operators_pages_hold_to_the_role(self):
        publisher = services.apply_for_publisher(self.dana, Publisher(slug="acme", name="Acme", support_email="dana@example.org"))
        page = "/operator/publishers/acme/"
        # An auditor and support read the store; neither changes anything there.
        for email in ("ada@example.org", "sam@example.org"):
            self.assertTrue(self.client.login(email=email, password=PASSWORD))
            self.assertContains(self.client.get(page), "Acme")
            answer = self.client.post(page, {"action": "approve", "message": ""}, HTTP_REFERER=STORE + page, follow=True)
            self.assertContains(answer, "reads this and does not change it")
            publisher.refresh_from_db()
            self.assertEqual(publisher.state, Publisher.APPLIED)
            self.assertEqual(self.client.post("/operator/publish/").status_code, 302)
        self.assertFalse(AuditEntry.objects.filter(action="publisher.approve").exists())
        self.assertFalse(AuditEntry.objects.filter(action__startswith="catalog").exists())
        # The reviewer decides, and does not open the money.
        self.assertTrue(self.client.login(email="rita@example.org", password=PASSWORD))
        with self.captureOnCommitCallbacks(execute=True):
            self.client.post(page, {"action": "approve", "message": "Welcome."})
        publisher.refresh_from_db()
        self.assertEqual(publisher.state, Publisher.APPROVED)
        answer = self.client.post("/operator/payouts/", {"until": "2026-12-01"})
        self.assertContains(answer, "Your role, reviewer, does not open this part", status_code=403)
        # Somebody who is not staff is not let in at all.
        self.assertTrue(self.client.login(email="dana@example.org", password=PASSWORD))
        self.assertEqual(self.client.get("/operator/").status_code, 403)

    def controls(self, page: str) -> list[str]:
        """What a page lets its reader change: the forms it posts, less the
        sign-out every page carries."""
        text = self.client.get(page).content.decode()
        return [form for form in re.findall(r'<form method="post".*?</form>', text, re.S) if "/signout/" not in form]

    def test_a_page_shows_the_controls_of_the_role_and_no_other(self):
        services.apply_for_publisher(self.dana, Publisher(slug="acme", name="Acme", support_email="dana@example.org"))
        pages = {  # the page, and who finds something to change there
            "/operator/": {"alex", "rita"},                     # publish the catalog
            "/operator/publishers/acme/": {"alex", "rita"},     # the decision
            "/operator/payouts/": {"alex"},                     # make the payouts
            "/operator/tax/": {"alex"},                         # enter a rate
            "/operator/promote/": {"alex"},                     # advertising: the settings
        }
        closed = {("rita", "/operator/payouts/"), ("rita", "/operator/tax/"), ("rita", "/operator/promote/"),
                  ("sam", "/operator/payouts/"), ("sam", "/operator/tax/"), ("sam", "/operator/promote/")}
        for name in ("alex", "rita", "sam", "ada"):
            self.assertTrue(self.client.login(email=name + "@example.org", password=PASSWORD))
            for page, changing in pages.items():
                answer = self.client.get(page)
                if (name, page) in closed:
                    self.assertEqual(answer.status_code, 403, (name, page))
                    continue
                self.assertEqual(answer.status_code, 200, (name, page))
                self.assertEqual(bool(self.controls(page)), name in changing, (name, page))
                if page != "/operator/promote/":
                    # Where the form went, the page says why; where it stayed, it does not.
                    self.assertEqual(b"data-read-only" in answer.content, name not in changing, (name, page))
        # A reader of the advertising settings sees the values, and cannot type in them.
        self.assertTrue(self.client.login(email="ada@example.org", password=PASSWORD))
        text = self.client.get("/operator/promote/").content.decode()
        fields = re.findall(r'<input form="setting-[^>]*>', text)
        self.assertTrue(fields and all(" disabled" in field for field in fields), fields[:1])
        self.assertContains(self.client.get("/operator/"), "Operator, auditor")
        self.assertTrue(self.client.login(email="alex@example.org", password=PASSWORD))
        text = self.client.get("/operator/promote/").content.decode()
        self.assertFalse(any(" disabled" in field for field in re.findall(r'<input form="setting-[^>]*>', text)))

    def test_the_apps_page_parts_the_pick_from_the_suspension(self):
        from ultrastore_portal.store.models import App

        publisher = services.apply_for_publisher(self.dana, Publisher(slug="acme", name="Acme", support_email="dana@example.org"))
        App.objects.create(publisher=publisher, app_id="org.acme.notes", name="Notes")
        seen = {}
        for name in ("alex", "rita", "sam", "ada"):
            self.assertTrue(self.client.login(email=name + "@example.org", password=PASSWORD))
            forms = self.controls("/operator/apps/")
            seen[name] = (any("/feature/" in form for form in forms), any("/suspend/" in form for form in forms))
        self.assertEqual(seen, {"alex": (True, True), "rita": (True, False), "sam": (False, True), "ada": (False, False)})

    # -- the team's applications -------------------------------------------
    def test_an_application_signs_an_operator_in(self):
        self.refused(self.signin("rita@example.org", "not the password"), 401, "bad_credentials")
        self.refused(self.signin("nobody@example.org"), 401, "bad_credentials")
        self.refused(self.signin("dana@example.org"), 403, "forbidden")
        self.assertEqual(self.client.post("/v1/operators/signin", "[]", content_type="application/json").status_code, 400)
        self.assertEqual(self.client.get("/v1/operators/signin").status_code, 405)
        answer = self.signin("Rita@Example.org").json()
        self.assertEqual(answer["hours"], 12)
        self.assertEqual(answer["operator"], {"id": str(self.rita.pk), "email": "rita@example.org", "name": "Rita", "shown_name": "Rita",
                                              "role": "reviewer", "roles": ["reviewer"], "permissions": sorted(PERMISSIONS["reviewer"]),
                                              "areas": ["feedback", "reports", "store", "news"], "two_factor": False,
                                              "two_factor_due": (timezone.localdate() + dt.timedelta(days=14)).isoformat()})
        rita = {"Authorization": "Bearer " + answer["token"]}
        self.assertEqual(self.client.get("/v1/operators/me", headers=rita).json()["role"], "reviewer")
        self.assertEqual(self.client.get("/v1/operators/me").status_code, 401)
        self.assertEqual(self.client.get("/v1/operators/me", headers={"Authorization": "Bearer nothing"}).status_code, 401)
        # The token is not kept, its hash is; the role is the account's, now.
        self.assertFalse(OperatorSession.objects.filter(token_hash=answer["token"]).exists())
        User.objects.filter(pk=self.rita.pk).update(operator_roles=["auditor"])
        self.assertEqual(self.client.get("/v1/operators/me", headers=rita).json()["role"], "auditor")
        # Signing out ends that session and no other.
        again = self.bearer("rita@example.org")
        self.assertEqual(self.client.post("/v1/operators/signout", headers=rita).json(), {"signed_out": True})
        self.assertEqual(self.client.post("/v1/operators/signout", headers=rita).json(), {"signed_out": False})
        self.assertEqual(self.client.get("/v1/operators/me", headers=rita).status_code, 401)
        self.assertEqual(self.client.get("/v1/operators/me", headers=again).status_code, 200)

    def test_a_session_ends_with_its_hours_the_password_and_the_account(self):
        sam = self.bearer("sam@example.org")
        OperatorSession.objects.update(expires=timezone.now() - dt.timedelta(minutes=1))
        self.assertEqual(self.client.get("/v1/operators/me", headers=sam).status_code, 401)
        sam = self.bearer("sam@example.org")
        self.sam.set_password("another long password")
        self.sam.save()
        self.assertEqual(self.client.get("/v1/operators/me", headers=sam).status_code, 401, "a new password ends what the old one started")
        ada = self.bearer("ada@example.org")
        User.objects.filter(pk=self.ada.pk).update(is_staff=False)
        self.assertEqual(self.client.get("/v1/operators/me", headers=ada).status_code, 401)
        self.refused(self.signin("ada@example.org"), 403, "forbidden")
        # An address that is not confirmed signs in nowhere.
        User.objects.filter(pk=self.rita.pk).update(email_verified=False)
        self.refused(self.signin("rita@example.org"), 401, "bad_credentials")
        # The daily maintenance takes the sessions over for a month away.
        OperatorSession.objects.update(expires=timezone.now() - dt.timedelta(days=31))
        closure.maintain()
        self.assertEqual(OperatorSession.objects.count(), 0)

    def test_guessing_a_password_is_slowed_down(self):
        for _ in range(10):
            self.refused(self.signin("alex@example.org", "a guess"), 401, "bad_credentials")
        self.refused(self.signin("alex@example.org"), 429, "too_many")
        self.assertEqual(self.signin("rita@example.org").status_code, 200, "counted per account")

    # -- the second factor -------------------------------------------------
    def test_the_codes(self):
        secret = totp.new_totp_secret()
        self.assertEqual(len(secret), 32)
        self.assertTrue(totp.verify_totp(secret, totp.totp_code(secret, 1_700_000_000), at=1_700_000_000))
        self.assertTrue(totp.verify_totp(secret, totp.totp_code(secret, 1_700_000_000), at=1_700_000_030), "one step of drift")
        self.assertFalse(totp.verify_totp(secret, totp.totp_code(secret, 1_700_000_000), at=1_700_000_090))
        self.assertTrue(totp.verify_totp("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ", "287082", at=59), "RFC 6238's SHA-1 vector")
        self.assertEqual(totp.matching_step("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ", "287082", at=59), 1)
        self.assertIsNone(totp.matching_step(secret, "12345", at=59))
        self.assertTrue(totp.otpauth_url(secret, "a@b.example", issuer="Ultra Store").startswith("otpauth://totp/Ultra%20Store:a%40b.example?secret=" + secret))
        codes = totp.new_recovery_codes()
        self.assertEqual((len(codes), len(set(codes)), len(codes[0])), (8, 8, 8))
        self.assertEqual(totp.hash_recovery(" ABCD-efgh "), totp.hash_recovery("abcdefgh"))

    def test_an_account_sets_its_second_factor_up_on_its_page(self):
        self.assertEqual(self.browser("rita@example.org").status_code, 302)
        self.assertContains(self.client.get("/account/"), "Two-factor sign-in</a>: off")
        page = "/account/two-factor/"
        self.assertContains(self.client.get(page), "The password alone signs this account in")
        # Setting up asks for the password; then the page shows the secret, as text and as a picture.
        self.assertContains(self.client.post(page, {"action": "setup", "password-password": "a guess"}), "That is not the password")
        self.assertFalse(TwoFactor.objects.exists())
        self.assertRedirects(self.client.post(page, {"action": "setup", "password-password": PASSWORD}), page)
        shown = self.client.get(page)
        secret = TwoFactor.objects.get(user=self.rita).secret
        self.assertContains(shown, " ".join(secret[i:i + 4] for i in range(0, 32, 4)))
        self.assertContains(shown, "<svg")
        self.assertContains(shown, "otpauth://totp/")
        self.assertFalse(two_factor.is_on(self.rita), "not on before the app proved it has the secret")
        # A wrong code, then the app's: on, and the recovery codes are shown once.
        self.assertContains(self.client.post(page, {"action": "enable", "code-code": "000000"}), "not the code the app shows")
        answer = self.client.post(page, {"action": "enable", "code-code": code_of(self.rita)})
        codes = re.findall(r"^[a-z2-9]{8}$", answer.content.decode(), re.M)
        self.assertEqual(len(codes), 8)
        self.assertTrue(two_factor.is_on(self.rita))
        self.assertNotIn(codes[0], str(TwoFactor.objects.get(user=self.rita).recovery), "kept as hashes")
        self.assertNotContains(self.client.get(page), codes[0])
        self.assertContains(self.client.get(page), "8 recovery codes left")
        self.assertContains(self.client.get("/account/"), "Two-factor sign-in</a>: on")
        # New codes and turning it off take the password.
        self.assertContains(self.client.post(page, {"action": "disable", "password-password": "a guess"}), "That is not the password")
        fresh = re.findall(r"^[a-z2-9]{8}$", self.client.post(page, {"action": "codes", "password-password": PASSWORD}).content.decode(), re.M)
        self.assertEqual(len(fresh), 8)
        self.assertFalse(two_factor.check(self.rita, codes[0]), "the old codes are worth nothing")
        self.assertTrue(two_factor.check(self.rita, fresh[0]))
        self.assertRedirects(self.client.post(page, {"action": "disable", "password-password": PASSWORD}), page)
        self.assertFalse(TwoFactor.objects.exists())

    def test_the_sign_in_page_asks_for_the_code(self):
        codes = self.turn_on(self.rita)
        TwoFactor.objects.update(last_step=0)   # the code that turned it on was this half-minute's
        answer = self.client.post("/account/signin/?next=/operator/", {"username": "rita@example.org", "password": PASSWORD})
        self.assertRedirects(answer, "/account/signin/code/", fetch_redirect_response=False)
        self.assertEqual(self.client.get("/operator/").status_code, 302, "the password alone signs nobody in")
        self.assertContains(self.client.get("/account/signin/code/"), "The password of rita@example.org was right")
        self.assertContains(self.client.post("/account/signin/code/", {"code": "000000"}), "not the code your app shows")
        self.assertEqual(self.client.get("/operator/").status_code, 302)
        code = code_of(self.rita)
        answer = self.client.post("/account/signin/code/", {"code": code})
        self.assertRedirects(answer, "/operator/", fetch_redirect_response=False)
        self.assertEqual(self.client.get("/operator/").status_code, 200)
        # The same code a second time is nobody's: a code is taken once. (The
        # very code, not what the app shows by now - that is the next
        # half-minute's once the clock has moved on, and good.)
        self.client.logout()
        self.browser("rita@example.org")
        self.assertContains(self.client.post("/account/signin/code/", {"code": code}), "not the code your app shows")
        # A recovery code signs in, once - spaces and capitals as a person types them.
        typed = codes[0][:4].upper() + " " + codes[0][4:]
        self.assertEqual(self.client.post("/account/signin/code/", {"code": typed}).status_code, 302)
        self.assertEqual(self.client.get("/account/").status_code, 200)
        self.client.logout()
        self.browser("rita@example.org")
        self.assertContains(self.client.post("/account/signin/code/", {"code": codes[0]}), "not the code your app shows")
        # Nothing owed: the page leads back to the sign-in.
        self.client.logout()
        self.assertRedirects(self.client.get("/account/signin/code/"), "/account/signin/")
        # An account without a second factor signs in as before.
        self.assertRedirects(self.browser("sam@example.org"), "/console/", fetch_redirect_response=False)

    def test_an_application_sends_the_second_factor_with_the_password(self):
        codes = self.turn_on(self.sam)
        TwoFactor.objects.update(last_step=0)
        self.refused(self.signin("sam@example.org"), 401, "two_factor_required")
        self.refused(self.signin("sam@example.org", totp="000000"), 401, "two_factor_required")
        self.refused(self.signin("sam@example.org", "not the password", totp=code_of(self.sam)), 401, "bad_credentials")
        code = code_of(self.sam)
        answer = self.signin("sam@example.org", totp=code)
        self.assertEqual((answer.status_code, answer.json()["operator"]["two_factor"]), (200, True))
        self.refused(self.signin("sam@example.org", totp=code), 401, "two_factor_required")   # taken once: the very code again
        self.assertEqual(self.signin("sam@example.org", recovery_code=codes[1]).status_code, 200)
        self.refused(self.signin("sam@example.org", recovery_code=codes[1]), 401, "two_factor_required")
        self.assertEqual(len(TwoFactor.objects.get(user=self.sam).recovery), 7)
        # An account erased leaves neither the secret nor a session.
        User.objects.filter(pk=self.sam.pk).update(is_staff=False)
        closure.erase(self.sam)
        self.assertFalse(TwoFactor.objects.filter(user=self.sam).exists() or OperatorSession.objects.filter(user=self.sam).exists())

    def test_the_admin_site_signs_in_at_the_account(self):
        answer = self.client.get("/admin/login/?next=/admin/accounts/user/")
        self.assertRedirects(answer, "/account/signin/?next=/admin/accounts/user/", fetch_redirect_response=False)
        self.assertRedirects(self.client.get("/admin/"), "/admin/login/?next=/admin/", fetch_redirect_response=False)
        self.assertEqual(self.client.post("/admin/login/", {"username": "alex@example.org", "password": PASSWORD}).status_code, 302)
        self.assertEqual(self.client.get("/admin/").status_code, 302, "no password is taken there")
        self.assertTrue(self.client.login(email="dana@example.org", password=PASSWORD))
        # Signed in and no operator: the chooser, which says why, and leads on to an account that is one.
        page = self.client.get("/admin/login/?next=/admin/accounts/user/", follow=True)
        self.assertEqual(page.redirect_chain, [("/account/choose/?next=/admin/accounts/user/", 302)])
        self.assertContains(page, "dana@example.org is not an operator")
        self.assertContains(page, "/account/signin/?next=%2Fadmin%2Faccounts%2Fuser%2F&amp;reauth=1")
        here = self.client.post("/account/signin/?reauth=1&next=/admin/", {"username": "alex@example.org", "password": PASSWORD})
        self.assertRedirects(here, "/admin/")
        dana = User.objects.get(email="dana@example.org")
        self.client.post("/account/choose/", {"account": dana.pk, "next": "/admin/"})
        back = self.client.get("/admin/", follow=True)
        self.assertEqual(back.request["PATH_INFO"], "/account/choose/")
        self.assertContains(back, "alex@example.org")
        away = self.client.get("/admin/login/?next=https://evil.example/", follow=True)
        self.assertNotContains(away, "evil.example")
        self.assertTrue(self.client.login(email="alex@example.org", password=PASSWORD))
        self.assertRedirects(self.client.get("/admin/login/"), "/admin/", fetch_redirect_response=False)
        # The account's page there shows the role and the second factor, never the secret.
        self.turn_on(self.rita)
        page = self.client.get(f"/admin/accounts/user/{self.rita.pk}/change/")
        self.assertContains(page, "reviewer")
        self.assertNotContains(page, TwoFactor.objects.get(user=self.rita).secret)
