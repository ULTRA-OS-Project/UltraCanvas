"""The recovery keys applications leave with the account, through the
account's own JSON service, and the UltraAccount application signing in as
the account's client: an application stores half of a key, anyone holding
the key's id asks for a mailed code, and the code releases the half."""

from __future__ import annotations

import datetime as dt
import re
from unittest import mock

from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.identity import recovery
from ultrastore_portal.identity.models import Client, RecoveryCode, RecoveryKey
from ultrastore_portal.store.models import AuditEntry

from .test_identity import ACCOUNT, PASSWORD, STORE, VERIFIER, challenge, query_of

User = get_user_model()
ESCROW_KEY = "5a" * 32
SECRET = "c3" * 32
LOOPBACK = "http://127.0.0.1:49152/callback"
SCOPE = "openid profile email offline_access recovery_keys"


class RecoveryCase(TestCase):
    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL="", OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="", ESCROW_KEY=ESCROW_KEY,
                                     RECOVERY_CODE_MINUTES=10, RECOVERY_CODES_PER_DAY=5)
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.user = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)

    # -- helpers ---------------------------------------------------------
    def sign_in(self, scope: str = SCOPE, client_id: str = "ultraaccount", redirect_uri: str = LOOPBACK) -> dict:
        """The tokens of an application that signed the person in."""
        self.assertTrue(self.client.login(email=self.user.email, password=PASSWORD))
        response = self.client.get("/oauth/authorize", {
            "response_type": "code", "client_id": client_id, "redirect_uri": redirect_uri, "scope": scope, "state": "st",
            "code_challenge": challenge(), "code_challenge_method": "S256"})
        if response.status_code == 200:
            response = self.client.post("/oauth/authorize/decide", {"request": response.context["key"], "decision": "allow"})
        self.assertEqual(response.status_code, 302, response.content[:300])
        tokens = self.client.post("/oauth/token", {"grant_type": "authorization_code", "code": query_of(response)["code"], "client_id": client_id,
                                                   "redirect_uri": redirect_uri, "code_verifier": VERIFIER})
        self.assertEqual(tokens.status_code, 200, tokens.content)
        return tokens.json()

    def bearer(self, tokens: dict | None = None) -> dict:
        return {"Authorization": "Bearer " + (tokens or self.sign_in())["access_token"]}

    def store(self, headers: dict, **fields):
        body = {"app": "UltraAuthenticator", "label": "dana-laptop", "secret": SECRET, **fields}
        with self.captureOnCommitCallbacks(execute=True):
            return self.client.post("/v1/me/recovery-keys", body, content_type="application/json", headers=headers)

    def stored(self, headers: dict | None = None) -> str:
        response = self.store(headers or self.bearer())
        self.assertEqual(response.status_code, 201, response.content)
        return response.json()["recovery_key"]["id"]

    def mailed_code(self) -> str:
        return re.search(r"Your code: (\d{6})", mail.outbox[-1].body).group(1)

    def ask_code(self, key_id: str):
        return self.client.post(f"/v1/recovery-keys/{key_id}/code", {"channel": "email"}, content_type="application/json")

    def release(self, key_id: str, code: str):
        return self.client.post(f"/v1/recovery-keys/{key_id}/release", {"code": code}, content_type="application/json")

    # -- the application signs in ------------------------------------------
    def test_ultraaccount_is_a_client_of_the_account_from_the_start(self):
        row = Client.objects.get(client_id="ultraaccount")
        self.assertEqual((row.kind, row.trusted, row.active, row.require_pkce), (Client.PUBLIC, True, True, True))
        self.assertEqual(row.allowed_scopes(), {*SCOPE.split(), "cloud_storage", "affiliate", "purchases", "verify"})
        row.full_clean()   # as the admin site would have made it
        self.assertTrue(row.allows_redirect(LOOPBACK))
        self.assertFalse(row.allows_redirect("http://127.0.0.1:49152/elsewhere"))
        self.assertFalse(row.allows_redirect("https://attacker.example/callback"))

    def test_ultraaccount_signs_in_on_the_machine_and_the_person_is_asked(self):
        self.assertTrue(self.client.login(email=self.user.email, password=PASSWORD))
        response = self.client.get("/oauth/authorize", {
            "response_type": "code", "client_id": "ultraaccount", "redirect_uri": LOOPBACK, "scope": SCOPE, "state": "st",
            "code_challenge": challenge(), "code_challenge_method": "S256"})
        # Ours, yet asked: anything on the machine can claim to be it.
        self.assertContains(response, "UltraAccount")
        self.assertContains(response, "To keep and remove the recovery keys of your applications")
        tokens = self.sign_in()
        self.assertEqual(set(tokens["scope"].split()), set(SCOPE.split()))
        self.assertIn("refresh_token", tokens)
        info = self.client.get("/oauth/userinfo", headers=self.bearer(tokens)).json()
        self.assertEqual((info["email"], info["email_verified"], info["name"]), ("dana@example.org", True, "Dana"))
        again = self.client.post("/oauth/token", {"grant_type": "refresh_token", "refresh_token": tokens["refresh_token"], "client_id": "ultraaccount"})
        self.assertEqual(again.status_code, 200, again.content)
        self.assertEqual(self.client.get("/v1/me/recovery-keys", headers=self.bearer(again.json())).status_code, 200)

    def test_the_discovery_document_says_where_an_application_sends_a_person(self):
        document = self.client.get("/.well-known/openid-configuration").json()
        self.assertEqual(document["ultraos_signup_page"], STORE + "/account/signup/")
        self.assertEqual(document["ultraos_account_page"], STORE + "/account/")
        self.assertEqual(document["ultraos_account_api"], STORE + "/v1")
        self.assertIn("recovery_keys", document["scopes_supported"])

    # -- a signed-in application ---------------------------------------------
    def test_an_application_leaves_a_key_and_the_person_is_told(self):
        headers = self.bearer()
        response = self.store(headers)
        self.assertEqual(response.status_code, 201, response.content)
        answer = response.json()
        key_id = answer["recovery_key"]["id"]
        self.assertRegex(key_id, r"^e-[0-9a-f]{32}$")
        self.assertEqual((answer["recovery_key"]["app"], answer["recovery_key"]["label"], answer["recovery_key"]["releases"]),
                         ("UltraAuthenticator", "dana-laptop", 0))
        self.assertEqual(answer["channels"], [{"channel": "email", "to": "da***@example.org"}])
        self.assertNotIn(SECRET, response.content.decode())
        # Sealed, not as handed in.
        row = RecoveryKey.objects.get(key_id=key_id)
        self.assertTrue(row.sealed.startswith("g1$"))
        self.assertNotIn(SECRET, row.sealed)
        self.assertEqual(recovery.unseal(key_id, self.user.pk, row.sealed).hex(), SECRET)
        self.assertEqual(len(mail.outbox), 1)
        self.assertIn("UltraAuthenticator (dana-laptop) left a recovery key", mail.outbox[0].body)
        self.assertEqual(mail.outbox[0].to, ["dana@example.org"])
        self.assertTrue(AuditEntry.objects.filter(action="recovery_key.add", detail__key=key_id).exists())
        listed = self.client.get("/v1/me/recovery-keys", headers=headers).json()
        self.assertEqual([key["id"] for key in listed["recovery_keys"]], [key_id])
        self.assertIn("no-store", self.client.get("/v1/me/recovery-keys", headers=headers)["Cache-Control"])

    def test_a_key_is_32_bytes_and_names_its_application(self):
        headers = self.bearer()
        for fields, code in [({"secret": "c3" * 31}, "bad_secret"), ({"secret": "zz" * 32}, "bad_secret"), ({"secret": ""}, "bad_secret"),
                             ({"secret": None}, "bad_secret"), ({"app": "  "}, "bad_request")]:
            response = self.store(headers, **fields)
            self.assertEqual((response.status_code, response.json()["error"]), (400, code), fields)
        response = self.client.post("/v1/me/recovery-keys", "[1]", content_type="application/json", headers=headers)
        self.assertEqual((response.status_code, response.json()["error"]), (400, "bad_request"))
        self.assertEqual(RecoveryKey.objects.count(), 0)

    def test_only_a_sign_in_that_was_granted_the_scope_manages_keys(self):
        self.assertEqual(self.client.get("/v1/me/recovery-keys").status_code, 401)
        refused = self.client.get("/v1/me/recovery-keys", headers={"Authorization": "Bearer nonsense"})
        self.assertEqual((refused.status_code, refused.json()["error"]), (401, "invalid_token"))
        self.assertIn("Bearer", refused["WWW-Authenticate"])
        # Signed in through the account, but not asked to keep keys.
        plain = self.bearer(self.sign_in(scope="openid profile email"))
        for response in [self.client.get("/v1/me/recovery-keys", headers=plain), self.store(plain),
                         self.client.delete("/v1/me/recovery-keys/e-" + "0" * 32, headers=plain)]:
            self.assertEqual((response.status_code, response.json()["error"]), (403, "insufficient_scope"))
        # A service that may not ask for the scope does not get it by asking.
        other = Client(client_id="some-app", name="Some App", kind=Client.PUBLIC, redirect_uris="http://127.0.0.1/cb")
        other.full_clean()
        other.save()
        tokens = self.sign_in(scope=SCOPE, client_id="some-app", redirect_uri="http://127.0.0.1:5000/cb")
        self.assertNotIn("recovery_keys", tokens["scope"].split())
        self.assertEqual(self.client.get("/v1/me/recovery-keys", headers=self.bearer(tokens)).status_code, 403)

    def test_a_refresh_for_less_does_not_manage_keys(self):
        tokens = self.sign_in()
        less = self.client.post("/oauth/token", {"grant_type": "refresh_token", "refresh_token": tokens["refresh_token"], "client_id": "ultraaccount",
                                                 "scope": "openid email"}).json()
        self.assertEqual(self.client.get("/v1/me/recovery-keys", headers=self.bearer(less)).status_code, 403)

    def test_a_key_is_removed_by_its_owner_only(self):
        headers = self.bearer()
        key_id = self.stored(headers)
        stranger = User.objects.create_user("eve@example.org", PASSWORD, email_verified=True)
        theirs = recovery.add(stranger, "UltraAuthenticator", "", SECRET)
        response = self.client.delete(f"/v1/me/recovery-keys/{theirs.key_id}", headers=headers)
        self.assertEqual((response.status_code, response.json()["error"]), (404, "no_such_key"))
        self.assertTrue(RecoveryKey.objects.filter(pk=theirs.pk).exists())
        self.assertEqual(self.client.delete(f"/v1/me/recovery-keys/{key_id}", headers=headers).json(), {"deleted": True})
        self.assertFalse(RecoveryKey.objects.filter(key_id=key_id).exists())
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").status_code, 404)
        self.assertTrue(AuditEntry.objects.filter(action="recovery_key.remove", detail__key=key_id).exists())

    def test_an_account_holds_twenty_keys(self):
        headers = self.bearer()
        with mock.patch.object(recovery, "MAX_KEYS", 2):
            self.stored(headers)
            self.stored(headers)
            response = self.store(headers)
        self.assertEqual((response.status_code, response.json()["error"]), (409, "too_many"))

    def test_without_an_escrow_key_nothing_is_kept_or_released(self):
        headers = self.bearer()
        key_id = self.stored(headers)
        with override_settings(ESCROW_KEY=""):
            for response in [self.store(headers), self.ask_code(key_id), self.release(key_id, "123456")]:
                self.assertEqual((response.status_code, response.json()["error"]), (503, "not_configured"))
            self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").status_code, 200)   # what it is for is still told
        self.assertEqual(RecoveryKey.objects.count(), 1)
        self.assertEqual(RecoveryCode.objects.count(), 0)

    # -- anyone holding the id -------------------------------------------------
    def test_a_mailed_code_releases_the_key(self):
        key_id = self.stored()
        self.client.logout()
        mail.outbox.clear()
        info = self.client.get(f"/v1/recovery-keys/{key_id}")
        self.assertEqual(info.json(), {"id": key_id, "app": "UltraAuthenticator", "label": "dana-laptop",
                                       "channels": [{"channel": "email", "to": "da***@example.org"}]})
        sent = self.ask_code(key_id)
        self.assertEqual(sent.json(), {"sent": True, "channel": "email", "to": "da***@example.org"})
        self.assertEqual(len(mail.outbox), 1)
        self.assertIn("recover the recovery key of UltraAuthenticator (dana-laptop)", " ".join(mail.outbox[0].body.split()))
        code = self.mailed_code()
        self.assertNotIn(code, RecoveryCode.objects.get().code_hash)
        released = self.release(key_id, code)
        self.assertEqual(released.json(), {"secret": SECRET, "app": "UltraAuthenticator"})
        self.assertIn("no-store", released["Cache-Control"])
        row = RecoveryKey.objects.get(key_id=key_id)
        self.assertEqual(row.releases, 1)
        self.assertIsNotNone(row.released_at)
        # The person is told, and the log has it.
        self.assertEqual(len(mail.outbox), 2)
        self.assertIn("was released just now", mail.outbox[1].body)
        self.assertTrue(AuditEntry.objects.filter(action="recovery_key.release", detail__key=key_id).exists())
        # A code is good once.
        again = self.release(key_id, code)
        self.assertEqual((again.status_code, again.json()["error"]), (400, "bad_code"))

    def test_a_code_typed_with_spaces_is_the_same_code(self):
        key_id = self.stored()
        self.ask_code(key_id)
        code = self.mailed_code()
        self.assertEqual(self.release(key_id, f" {code[:3]} {code[3:]} ").status_code, 200)

    def test_five_wrong_codes_spend_the_code(self):
        key_id = self.stored()
        self.ask_code(key_id)
        code = self.mailed_code()
        wrong = f"{(int(code) + 1) % 10 ** 6:06d}"
        for _ in range(5):
            response = self.release(key_id, wrong)
            self.assertEqual((response.status_code, response.json()["error"]), (400, "bad_code"))
        self.assertEqual(RecoveryCode.objects.get().attempts, 5)
        self.assertEqual(self.release(key_id, code).status_code, 400)   # the right one, too late
        self.assertEqual(RecoveryKey.objects.get(key_id=key_id).releases, 0)

    def test_a_code_runs_out(self):
        key_id = self.stored()
        self.ask_code(key_id)
        code = self.mailed_code()
        RecoveryCode.objects.update(expires=timezone.now() - dt.timedelta(seconds=1))
        self.assertEqual(self.release(key_id, code).status_code, 400)

    def test_a_code_for_one_key_does_not_release_another(self):
        headers = self.bearer()
        first, second = self.stored(headers), self.stored(headers)
        self.ask_code(first)
        code = self.mailed_code()
        response = self.release(second, code)
        self.assertEqual((response.status_code, response.json()["error"]), (400, "bad_code"))
        self.assertEqual(self.release(first, code).status_code, 200)   # and trying the other did not cost a try

    def test_one_code_a_minute_and_five_a_day_for_the_account(self):
        headers = self.bearer()
        first, second = self.stored(headers), self.stored(headers)
        self.assertEqual(self.ask_code(first).status_code, 200)
        soon = self.ask_code(second)   # another key of the same account
        self.assertEqual((soon.status_code, soon.json()["error"]), (429, "code_sent"))
        for _ in range(4):
            RecoveryCode.objects.update(created=timezone.now() - dt.timedelta(minutes=2))
            self.assertEqual(self.ask_code(first).status_code, 200)
        RecoveryCode.objects.update(created=timezone.now() - dt.timedelta(minutes=2))
        sixth = self.ask_code(second)
        self.assertEqual((sixth.status_code, sixth.json()["error"]), (429, "too_many_codes"))
        # The next day they are counted no more.
        RecoveryCode.objects.update(created=timezone.now() - dt.timedelta(days=1, minutes=1))
        self.assertEqual(self.ask_code(second).status_code, 200)

    def test_asking_again_ends_the_code_before(self):
        key_id = self.stored()
        self.ask_code(key_id)
        old = self.mailed_code()
        RecoveryCode.objects.update(created=timezone.now() - dt.timedelta(minutes=2))
        self.ask_code(key_id)
        new = self.mailed_code()
        if old != new:
            self.assertEqual(self.release(key_id, old).status_code, 400)
        RecoveryCode.objects.filter(used__isnull=True).update(attempts=0)
        self.assertEqual(self.release(key_id, new).status_code, 200)

    def test_a_code_goes_to_a_verified_address_only(self):
        key_id = self.stored()
        response = self.client.post(f"/v1/recovery-keys/{key_id}/code", {"channel": "sms"}, content_type="application/json")
        self.assertEqual((response.status_code, response.json()["error"]), (400, "bad_channel"))
        User.objects.filter(pk=self.user.pk).update(email_verified=False)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").json()["channels"], [])
        self.assertEqual(self.ask_code(key_id).json()["error"], "bad_channel")

    def test_a_code_that_could_not_be_mailed_is_not_one_of_the_days(self):
        key_id = self.stored()
        with mock.patch.object(recovery, "send_mail", side_effect=OSError("no mail server")), self.assertLogs(recovery.log, "ERROR"):
            response = self.ask_code(key_id)
        self.assertEqual((response.status_code, response.json()["error"]), (503, "mail_failed"))
        self.assertEqual(RecoveryCode.objects.count(), 0)
        self.assertEqual(self.ask_code(key_id).status_code, 200)

    def test_an_unknown_id_is_not_found_and_asking_is_slowed(self):
        response = self.client.get("/v1/recovery-keys/e-" + "0" * 32)
        self.assertEqual((response.status_code, response.json()["error"]), (404, "no_such_key"))
        for _ in range(60):
            self.release("e-" + "0" * 32, "000000")
            cache.clear()                   # whichever worker process is asked
        slowed = self.release("e-" + "0" * 32, "000000")
        self.assertEqual((slowed.status_code, slowed.json()["error"]), (429, "too_many_requests"))
        # A guess is counted by the network: the address next to it is the same asker, another network is not.
        near = self.client.post("/v1/recovery-keys/e-" + "0" * 32 + "/release", {"code": "000000"}, content_type="application/json", REMOTE_ADDR="127.0.0.9")
        self.assertEqual(near.status_code, 429)
        far = self.client.post("/v1/recovery-keys/e-" + "0" * 32 + "/release", {"code": "000000"}, content_type="application/json", REMOTE_ADDR="198.51.100.7")
        self.assertEqual(far.status_code, 404)

    def test_only_the_methods_each_address_has(self):
        key_id = self.stored()
        self.assertEqual(self.client.post(f"/v1/recovery-keys/{key_id}", {}, content_type="application/json").status_code, 405)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}/release").status_code, 405)
        self.assertEqual(self.client.get(f"/v1/me/recovery-keys/{key_id}").status_code, 405)

    # -- the account's states ------------------------------------------------
    def test_a_closed_accounts_keys_are_not_released_and_an_erased_ones_are_gone(self):
        key_id = self.stored()
        self.ask_code(key_id)
        code = self.mailed_code()
        with self.captureOnCommitCallbacks(execute=True):
            closure.close(self.user)
        for response in [self.client.get(f"/v1/recovery-keys/{key_id}"), self.release(key_id, code)]:
            self.assertEqual((response.status_code, response.json()["error"]), (403, "account_closed"))
        closure.reactivate(self.user)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").status_code, 200)
        closure.erase(User.objects.get(pk=self.user.pk))
        self.assertEqual(RecoveryKey.objects.count(), 0)
        self.assertEqual(RecoveryCode.objects.count(), 0)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").status_code, 404)

    def test_a_new_password_signs_the_application_out_and_keeps_the_keys(self):
        tokens = self.sign_in()
        key_id = self.stored(self.bearer(tokens))
        user = User.objects.get(pk=self.user.pk)
        user.set_password("another-long-passphrase")
        user.save()
        self.assertEqual(self.client.get("/v1/me/recovery-keys", headers=self.bearer(tokens)).status_code, 401)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key_id}").status_code, 200)

    # -- the account's page ---------------------------------------------------
    def test_the_accounts_page_lists_the_keys_and_removes_one(self):
        key_id = self.stored()
        page = self.client.get("/account/")
        self.assertContains(page, "Recovery keys")
        self.assertContains(page, "dana-laptop")
        stranger = User.objects.create_user("eve@example.org", PASSWORD, email_verified=True)
        theirs = recovery.add(stranger, "UltraAuthenticator", "eves", SECRET)
        self.assertNotContains(page, "eves")
        self.client.post(f"/account/recovery-keys/{theirs.key_id}/remove/")
        self.assertTrue(RecoveryKey.objects.filter(pk=theirs.pk).exists())
        self.assertEqual(self.client.get(f"/account/recovery-keys/{key_id}/remove/").status_code, 405)
        response = self.client.post(f"/account/recovery-keys/{key_id}/remove/")
        self.assertRedirects(response, "/account/")
        self.assertFalse(RecoveryKey.objects.filter(key_id=key_id).exists())
        self.assertNotContains(self.client.get("/account/"), "dana-laptop")

    def test_cleanup_removes_codes_of_no_more_use(self):
        key_id = self.stored()
        self.ask_code(key_id)
        RecoveryCode.objects.update(created=timezone.now() - dt.timedelta(days=3))
        self.assertEqual(recovery.cleanup(), 1)


class RecoveryTwoHostsCase(TestCase):
    """With the account at its own address the keys are the account's
    host's, and the store's host has none of it."""

    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL=ACCOUNT, OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="", ESCROW_KEY=ESCROW_KEY,
                                     ALLOWED_HOSTS=["store.ultraos.eu", "account.ultraos.eu"])
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.user = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)

    def test_the_keys_live_at_the_accounts_address(self):
        key = recovery.add(self.user, "UltraAuthenticator", "", SECRET)
        at_account = {"HTTP_HOST": "account.ultraos.eu", "secure": True}
        at_store = {"HTTP_HOST": "store.ultraos.eu", "secure": True}
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key.key_id}", **at_account).status_code, 200)
        self.assertEqual(self.client.get(f"/v1/recovery-keys/{key.key_id}", **at_store).status_code, 404)
        self.assertEqual(self.client.get("/v1/me/recovery-keys", **at_account).status_code, 401)
        self.assertEqual(self.client.get("/v1/me/recovery-keys", **at_store).status_code, 404)
        document = self.client.get("/.well-known/openid-configuration", **at_account).json()
        self.assertEqual(document["ultraos_signup_page"], ACCOUNT + "/signup/")
        self.assertEqual(document["ultraos_account_page"], ACCOUNT + "/")
        self.assertEqual(document["ultraos_account_api"], ACCOUNT + "/v1")
        # The store's own catalog service is untouched on the store's host.
        self.assertEqual(self.client.get("/v1/categories", **at_store).status_code, 200)
        self.assertEqual(self.client.get("/v1/categories", **at_account).status_code, 404)
