"""Several accounts on one browser, end to end through the pages: signing
in as someone else adds an account, the chooser picks the one to go on
with, an application's sign-in goes by it (prompt=select_account) or by the
sign-up page (prompt=create) and still ends at the application."""

from __future__ import annotations

from urllib.parse import parse_qs, urlsplit

from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.test import Client as Browser
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.identity import sessions
from ultrastore_portal.identity.models import Client, SignIn
from ultrastore_portal.store.models import TermsVersion

from .test_identity import ACCOUNT, PASSWORD, STORE, VERIFIER, challenge, query_of

User = get_user_model()
APP_CALLBACK = "http://127.0.0.1:49152/callback"
SITE_CALLBACK = "https://cloud.example/callback"


class ChooserCase(TestCase):
    """One host: the account's pages under /account/."""

    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL="", OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="")
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.dana = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)
        self.eve = User.objects.create_user("eve@example.org", PASSWORD, name="Eve", email_verified=True)
        self.app = Client.objects.get(client_id="ultraaccount")   # the desktop's client, made by the migration
        self.site = Client(client_id="ultracloud-test", name="Some Cloud", kind=Client.PUBLIC, trusted=True, redirect_uris=SITE_CALLBACK)
        self.site.full_clean()
        self.site.save()

    # -- helpers ---------------------------------------------------------
    def password(self, email: str, path: str = "/account/signin/?reauth=1"):
        return self.client.post(path, {"username": email, "password": PASSWORD})

    def who(self):
        return self.client.get("/account/").wsgi_request.user

    def request(self, client=None, **extra) -> dict:
        client = client or self.app
        params = {"response_type": "code", "client_id": client.client_id, "redirect_uri": APP_CALLBACK if client is self.app else SITE_CALLBACK,
                  "scope": "openid profile email", "state": "st-1", "nonce": "n-1", "code_challenge": challenge(), "code_challenge_method": "S256"}
        params.update(extra)
        return params

    def next_of(self, response) -> str:
        return parse_qs(urlsplit(response["Location"]).query)["next"][0]

    def email_for(self, code: str, client=None) -> str:
        """Whose account a code is for, asked as the service would."""
        client = client or self.app
        tokens = self.client.post("/oauth/token", {"grant_type": "authorization_code", "code": code, "client_id": client.client_id, "code_verifier": VERIFIER,
                                                   "redirect_uri": APP_CALLBACK if client is self.app else SITE_CALLBACK})
        self.assertEqual(tokens.status_code, 200, tokens.content)
        return self.client.get("/oauth/userinfo", headers={"Authorization": "Bearer " + tokens.json()["access_token"]}).json()["email"]

    def allow(self, page) -> str:
        self.assertEqual(page.status_code, 200, page.get("Location", ""))
        response = self.client.post("/oauth/authorize/decide", {"request": page.context["key"], "decision": "allow"})
        return query_of(response)["code"]

    # -- several accounts ------------------------------------------------
    def test_signing_in_as_someone_else_adds_an_account(self):
        self.password("dana@example.org")
        first = self.client.session["auth_time"]
        self.password("eve@example.org")
        self.assertEqual(self.who(), self.eve)
        # Both are signed in: the first one's sign-in did not end.
        self.assertEqual(SignIn.objects.filter(ended__isnull=True).count(), 2)
        page = self.client.get("/account/choose/")
        self.assertEqual([(entry["user"].email, entry["current"]) for entry in page.context["accounts"]], [("eve@example.org", True), ("dana@example.org", False)])
        self.assertContains(page, "Use another account")
        self.assertContains(page, "Create an account")
        self.assertContains(self.client.get("/account/"), "Also signed in on this browser: dana@example.org.")
        # Back to the first, without a password - with the sign-in it had, and when it was.
        self.assertEqual(self.client.post("/account/choose/", {"account": self.dana.pk})["Location"], "/account/")
        self.assertEqual(self.who(), self.dana)
        self.assertEqual((SignIn.objects.count(), self.client.session["auth_time"]), (2, first))
        self.assertEqual([entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]], ["dana@example.org", "eve@example.org"])
        # Signing out signs every account of this browser out.
        self.client.post("/account/signout/")
        self.assertEqual(SignIn.objects.filter(ended__isnull=True).count(), 0)
        self.assertEqual(self.client.get("/account/choose/")["Location"], "/account/signin/")

    def test_the_same_person_signing_in_again_is_still_one_account(self):
        self.password("dana@example.org")
        self.password("eve@example.org")
        self.password("dana@example.org")   # the one waiting gives the password again: the same sign-in, as of now
        self.assertEqual(self.who(), self.dana)
        self.assertEqual((SignIn.objects.count(), len(self.client.get("/account/choose/").context["accounts"])), (2, 2))

    def test_a_sign_in_that_ended_elsewhere(self):
        """The other account takes its place for the next page; what was sent
        from a page of the first is not done as the other, and the first does
        not wait here with a new sign-in."""
        self.password("dana@example.org")
        self.password("eve@example.org")
        SignIn.objects.filter(user=self.eve).update(ended=timezone.now())     # "sign out everywhere", on another browser
        answer = self.client.post("/account/", {"name": "Changed"})
        self.assertRedirects(answer, "/account/", fetch_redirect_response=False)
        self.dana.refresh_from_db()
        self.assertEqual(self.dana.name, "Dana")
        self.assertEqual(self.who(), self.dana)
        self.assertEqual([entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]], ["dana@example.org"])
        self.assertFalse(SignIn.objects.filter(user=self.eve, ended=None).exists())
        SignIn.objects.filter(user=self.dana).update(ended=timezone.now())
        self.assertFalse(self.who().is_authenticated)

    def test_a_browser_keeps_a_few_accounts_not_a_pile(self):
        people = [User.objects.create_user(f"p{n}@example.org", PASSWORD, email_verified=True) for n in range(sessions.MAX_ACCOUNTS + 1)]
        for person in people:
            self.password(person.email)
        listed = [entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]]
        self.assertEqual((len(listed), listed[0]), (sessions.MAX_ACCOUNTS, people[-1].email))
        self.assertNotIn(people[0].email, listed)   # the one waiting longest was signed out
        self.assertIsNotNone(SignIn.objects.get(user=people[0]).ended)

    def test_a_waiting_account_is_good_only_while_its_sign_in_is(self):
        self.password("dana@example.org")
        self.password("eve@example.org")
        self.dana.set_password("another-long-passphrase")
        self.dana.save()   # a new password, set anywhere: every sign-in of that account ends
        self.assertEqual([entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]], ["eve@example.org"])
        gone = self.client.post("/account/choose/", {"account": self.dana.pk})
        self.assertEqual(gone["Location"], "/account/signin/?reauth=1")
        self.assertEqual(self.who(), self.eve)
        # Someone who was never signed in here cannot be picked at all.
        stranger = User.objects.create_user("zed@example.org", PASSWORD, email_verified=True)
        self.client.post("/account/choose/", {"account": stranger.pk})
        self.assertEqual(self.who(), self.eve)

    def test_where_to_go_on_is_a_path_of_the_account_and_nothing_else(self):
        self.password("dana@example.org")
        for target in ("https://elsewhere.example/", "//elsewhere.example/", "elsewhere"):
            self.assertEqual(self.client.post("/account/choose/", {"account": self.dana.pk, "next": target})["Location"], "/account/")
            self.assertNotContains(self.client.get("/account/choose/", {"next": target}), "elsewhere")
        self.assertEqual(self.client.post("/account/choose/", {"account": self.dana.pk, "next": "/account/leave/"})["Location"], "/account/leave/")

    # -- a service asks which account ------------------------------------
    def test_an_application_asks_which_account(self):
        self.password("dana@example.org")
        asked = self.client.get("/oauth/authorize", self.request(prompt="select_account"))
        self.assertTrue(asked["Location"].startswith("/account/choose/?next="))
        way_back = self.next_of(asked)
        page = self.client.get(asked["Location"])
        self.assertContains(page, "dana@example.org")
        # The way back, opened by hand without choosing, leads to the chooser again.
        self.assertTrue(self.client.get(way_back)["Location"].startswith("/account/choose/"))
        chosen = self.client.post("/account/choose/", {"account": self.dana.pk, "next": way_back})
        self.assertEqual(chosen["Location"], way_back)
        consent = self.client.get(way_back)
        self.assertContains(consent, "dana@example.org")
        self.assertContains(consent, "Use another account")
        self.assertEqual(self.email_for(self.allow(consent)), "dana@example.org")

    def test_use_another_account_from_the_chooser(self):
        self.password("dana@example.org")
        asked = self.client.get("/oauth/authorize", self.request(prompt="select_account"))
        page = self.client.get(asked["Location"])
        add = page.context["add_url"]
        self.assertContains(self.client.get(add), "Sign in")   # the page, although someone is signed in
        back = self.password("eve@example.org", add)
        consent = self.client.get(back["Location"])   # the password was the choice: no chooser again
        self.assertEqual(self.email_for(self.allow(consent)), "eve@example.org")
        self.assertEqual(len(self.client.get("/account/choose/").context["accounts"]), 2)

    def test_nobody_signed_in_is_asked_for_the_password_not_for_a_choice(self):
        asked = self.client.get("/oauth/authorize", self.request(prompt="select_account"))
        self.assertTrue(asked["Location"].startswith("/account/signin/?next="))
        self.assertNotIn("reauth", asked["Location"])
        page = self.client.get(asked["Location"])
        # The way to the sign-up page takes the request with it.
        self.assertContains(page, "/account/signup/?next=%2Foauth%2Fauthorize")
        back = self.password("dana@example.org", asked["Location"])
        self.assertEqual(self.email_for(self.allow(self.client.get(back["Location"]))), "dana@example.org")

    def test_more_than_one_account_is_a_question_in_itself(self):
        self.password("dana@example.org")
        self.password("eve@example.org")
        # A service of ours that never asks: with two accounts here, it is asked for it.
        asked = self.client.get("/oauth/authorize", self.request(self.site))
        self.assertTrue(asked["Location"].startswith("/account/choose/?next="))
        way_back = self.next_of(asked)
        self.client.post("/account/choose/", {"account": self.dana.pk, "next": way_back})   # the one that was waiting
        self.assertEqual(self.email_for(query_of(self.client.get(way_back))["code"], self.site), "dana@example.org")
        # prompt=none shows no page: the account the browser acts as.
        silent = self.client.get("/oauth/authorize", self.request(self.site, prompt="none"))
        self.assertEqual(self.email_for(query_of(silent)["code"], self.site), "dana@example.org")
        # With one account there is nothing to ask.
        solo = Browser()
        solo.post("/account/signin/", {"username": "eve@example.org", "password": PASSWORD})
        self.assertIn("code", query_of(solo.get("/oauth/authorize", self.request(self.site))))

    def test_a_consent_page_left_open_is_not_another_accounts(self):
        self.password("dana@example.org")
        self.password("eve@example.org")
        asked = self.client.get("/oauth/authorize", self.request(prompt="select_account"))
        way_back = self.next_of(asked)
        self.client.post("/account/choose/", {"account": self.eve.pk, "next": way_back})
        consent = self.client.get(way_back)   # as Eve
        self.client.post("/account/choose/", {"account": self.dana.pk})   # another tab: the browser acts as Dana now
        late = self.client.post("/oauth/authorize/decide", {"request": consent.context["key"], "decision": "allow"})
        self.assertContains(late, "no longer open", status_code=400)

    # -- a new account ---------------------------------------------------
    def test_an_application_sends_a_person_to_register(self):
        self.password("dana@example.org")
        asked = self.client.get("/oauth/authorize", self.request(prompt="create"))
        self.assertTrue(asked["Location"].startswith("/account/signup/?next="))
        way_back = self.next_of(asked)
        page = self.client.get(asked["Location"])   # the form, although someone is signed in
        self.assertContains(page, "You are signed in as dana@example.org")
        self.assertTrue(self.client.get(way_back)["Location"].startswith("/account/signup/"))   # by hand: nothing was created
        sent = self.client.post(asked["Location"], {"name": "Noa", "email": "noa@example.org", "password": PASSWORD, "password_again": PASSWORD})
        self.assertContains(sent, "in this browser")
        self.assertEqual(self.who(), self.dana)   # nothing changes until the address is proven
        link = [line for line in mail.outbox[-1].body.splitlines() if "/account/verify/" in line][0].replace(STORE, "")
        confirmed = self.client.get(link)
        self.assertEqual(confirmed["Location"], way_back)
        consent = self.client.get(way_back)
        self.assertContains(consent, "noa@example.org")
        self.assertEqual(self.email_for(self.allow(consent)), "noa@example.org")
        # The new account is added; the one that was signed in still is.
        self.assertEqual([entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]], ["noa@example.org", "dana@example.org"])
        # The link is no second password: opened again, it signs nobody in and leads nowhere new.
        self.client.post("/account/signout/")
        self.assertEqual(self.client.get(link)["Location"], "/account/signin/")

    def test_the_mailed_link_adds_an_account_only_in_the_browser_that_made_it(self):
        self.password("dana@example.org")
        asked = self.client.get("/oauth/authorize", self.request(prompt="create"))
        self.client.post(asked["Location"], {"name": "Noa", "email": "noa@example.org", "password": PASSWORD, "password_again": PASSWORD})
        link = [line for line in mail.outbox[-1].body.splitlines() if "/account/verify/" in line][0].replace(STORE, "")
        # Another browser, signed in as someone else: the address is proven, nobody is switched, nothing is added.
        other = Browser()
        other.post("/account/signin/", {"username": "eve@example.org", "password": PASSWORD})
        other.get(link)
        self.assertTrue(User.objects.get(email="noa@example.org").email_verified)
        self.assertEqual(other.get("/account/").wsgi_request.user, self.eve)
        self.assertEqual(len(other.get("/account/choose/").context["accounts"]), 1)
        # An address that already has an account, typed into the form: no way in by the form.
        self.client.post("/account/signup/?next=/account/", {"name": "X", "email": "eve@example.org", "password": PASSWORD, "password_again": PASSWORD})
        self.assertNotEqual((self.client.session.get("signed_up") or {}).get("user"), self.eve.pk)

    def register_from_the_application(self, browser=None):
        """*Create an account* in the application, the form filled in; the
        way back and the mailed link."""
        browser = browser or self.client
        asked = browser.get("/oauth/authorize", self.request(prompt="create"))
        sent = browser.post(asked["Location"], {"name": "Noa", "email": "noa@example.org", "password": PASSWORD, "password_again": PASSWORD})
        link = [line for line in mail.outbox[-1].body.splitlines() if "/account/verify/" in line][0].replace(STORE, "")
        return self.next_of(asked), link, sent

    def test_the_link_opened_in_another_browser_says_where_to_sign_in(self):
        way_back, link, sent = self.register_from_the_application()
        self.assertContains(sent, "it takes you on to UltraAccount")
        self.assertIn("Open it in the browser you registered in: it takes you on to UltraAccount.", mail.outbox[-1].body)
        # Another browser (the mail program's, a phone): signed in there, and told
        # what is left to do - not left in the store's console with the application none the wiser.
        other = Browser()
        page = other.get(link)
        self.assertContains(page, "One step is left, in UltraAccount.")
        self.assertContains(page, "opened in another browser")
        self.assertContains(page, "Sign in with the browser")
        self.assertEqual(other.get("/account/").wsgi_request.user.email, "noa@example.org")
        # The browser that registered goes on from its *Check your mail* page, with the password.
        go_on = sent.context["go_on_url"]
        self.assertIn("login_hint=noa%40example.org", go_on)
        back = self.client.post(go_on, {"username": "noa@example.org", "password": PASSWORD})
        self.assertEqual(back["Location"], way_back)
        self.assertEqual(self.email_for(self.allow(self.client.get(way_back))), "noa@example.org")

    def test_the_link_opened_after_the_application_stopped_waiting(self):
        way_back, link, _ = self.register_from_the_application()
        session = self.client.session
        session["signed_up"] = {**session["signed_up"], "at": session["signed_up"]["at"] - 31 * 60}
        session.save()
        page = self.client.get(link)   # no way back to a port nobody listens on any more
        self.assertContains(page, "One step is left, in UltraAccount.")
        self.assertContains(page, "no longer waiting")
        self.assertEqual(self.who().email, "noa@example.org")

    def test_the_link_opened_where_someone_else_is_signed_in(self):
        _, link, _ = self.register_from_the_application()
        other = Browser()
        other.post("/account/signin/", {"username": "eve@example.org", "password": PASSWORD})
        page = other.get(link)
        self.assertContains(page, "The account <b>noa@example.org</b> is ready.")
        self.assertContains(page, "Go back to UltraAccount and sign in there")
        self.assertEqual(other.get("/account/").wsgi_request.user, self.eve)   # nobody is switched
        # Opened once more, anywhere: the link is no second password and says nothing new.
        self.assertEqual(Browser().get(link)["Location"], "/account/signin/")

    def test_a_link_sent_again_names_the_same_application(self):
        self.register_from_the_application()
        self.client.post("/account/resend/", {"email": "noa@example.org"})
        again = [line for line in mail.outbox[-1].body.splitlines() if "/account/verify/" in line][0].replace(STORE, "")
        self.assertContains(Browser().get(again), "One step is left, in UltraAccount.")
        self.assertIn("it takes you on to UltraAccount", mail.outbox[-1].body)

    def test_registering_or_signing_in_from_the_sign_up_page(self):
        asked = self.client.get("/oauth/authorize", self.request(prompt="create"))
        page = self.client.get(asked["Location"])
        sign_in = [href for _, label, href in page.context["below"] if label == "Sign in"][0]
        back = self.password("dana@example.org", sign_in)   # "Already have an account?"
        self.assertEqual(self.email_for(self.allow(self.client.get(back["Location"]))), "dana@example.org")

    def test_the_sign_up_page_alone(self):
        # No way back: the mailed link ends where it always did.
        self.client.post("/account/signup/", {"name": "Noa", "email": "noa@example.org", "password": PASSWORD, "password_again": PASSWORD})
        link = [line for line in mail.outbox[-1].body.splitlines() if "/account/verify/" in line][0].replace(STORE, "")
        self.assertEqual(self.client.get(link)["Location"], "/console/")
        self.assertEqual(self.who().email, "noa@example.org")

    def test_the_account_says_what_it_can_be_asked(self):
        document = self.client.get("/.well-known/openid-configuration").json()
        self.assertEqual(document["prompt_values_supported"], ["none", "login", "consent", "select_account", "create"])
        refused = self.client.get("/oauth/authorize", self.request(prompt="none create"))
        self.assertEqual(query_of(refused)["error"], "invalid_request")

    def test_a_service_signs_one_of_the_accounts_out(self):
        self.password("dana@example.org")
        tokens = self.client.post("/oauth/token", {
            "grant_type": "authorization_code", "client_id": self.site.client_id, "code_verifier": VERIFIER, "redirect_uri": SITE_CALLBACK,
            "code": query_of(self.client.get("/oauth/authorize", self.request(self.site)))["code"]}).json()
        self.password("eve@example.org")   # Dana waits beside Eve
        self.client.get("/oauth/logout", {"id_token_hint": tokens["id_token"]})
        self.assertEqual(self.who(), self.eve)   # the one it was about, and no other
        self.assertEqual([entry["user"].email for entry in self.client.get("/account/choose/").context["accounts"]], ["eve@example.org"])
        self.assertIsNotNone(SignIn.objects.get(user=self.dana).ended)


@override_settings(ALLOWED_HOSTS=["store.ultraos.eu", "account.ultraos.eu", "testserver"])
class ChooserTwoHostsCase(TestCase):
    """The account at an address of its own: the chooser is the account's,
    and the store follows the sign-in it was given."""

    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL=ACCOUNT, OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="")
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.dana = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)
        self.eve = User.objects.create_user("eve@example.org", PASSWORD, name="Eve", email_verified=True)
        TermsVersion.objects.create(version=1, text="Be good.")
        self.store = Browser(HTTP_HOST="store.ultraos.eu")
        self.account = Browser(HTTP_HOST="account.ultraos.eu")

    def follow(self, browser, response):
        for _ in range(12):
            if response.status_code not in (301, 302):
                return browser, response
            host = urlsplit(response["Location"]).netloc
            if host:
                browser = self.account if host == "account.ultraos.eu" else self.store
            response = browser.get(response["Location"])
        self.fail("redirects without an end")

    def test_the_store_asks_which_account_and_follows_it(self):
        self.account.post("/signin/", {"username": "dana@example.org", "password": PASSWORD})
        self.account.post("/signin/?reauth=1", {"username": "eve@example.org", "password": PASSWORD})
        # The chooser is the account's own page: at its host, and the store's address leads there.
        self.assertEqual(self.store.get("/account/choose/")["Location"], ACCOUNT + "/choose/")
        browser, page = self.follow(self.store, self.store.get("/console/"))
        self.assertIs(browser, self.account)
        self.assertContains(page, "Choose an account")
        way_back = page.context["next"]
        browser, response = self.follow(self.account, self.account.post("/choose/", {"account": self.dana.pk, "next": way_back}))
        self.assertEqual((browser is self.store, response.wsgi_request.user), (True, self.dana))
        # The account's host acts as Dana now, too; Eve waits beside her.
        self.assertEqual(self.account.get("/").wsgi_request.user, self.dana)
        self.account.post("/choose/", {"account": self.eve.pk})
        self.assertEqual(self.store.get("/").wsgi_request.user, self.dana)   # the store keeps the sign-in it was given
        # Signing out at the account signs every account out, and the store with them.
        self.account.post("/signout/")
        self.assertEqual(SignIn.objects.filter(ended__isnull=True).count(), 0)
        self.assertFalse(self.store.get("/").wsgi_request.user.is_authenticated)

    def test_an_application_registers_someone_nobody_knows_yet(self):
        """Nobody is signed in anywhere: *Create an account* in the
        application, the form, the mailed link in the same browser - and
        the browser is back at the application's request, not in the store."""
        params = {"response_type": "code", "client_id": "ultraaccount", "redirect_uri": APP_CALLBACK, "scope": "openid profile email offline_access",
                  "state": "st-1", "code_challenge": challenge(), "code_challenge_method": "S256", "prompt": "create"}
        asked = self.account.get("/oauth/authorize", params)
        self.assertTrue(asked["Location"].startswith("/signup/?next="))
        sent = self.account.post(asked["Location"], {"name": "Noa", "email": "noa@example.org", "password": PASSWORD, "password_again": PASSWORD})
        self.assertContains(sent, "in this browser")
        link = [line for line in mail.outbox[-1].body.splitlines() if "/verify/" in line][0]
        self.assertTrue(link.startswith(ACCOUNT + "/verify/"))
        confirmed = self.account.get(link.replace(ACCOUNT, ""))
        self.assertTrue(confirmed["Location"].startswith("/oauth/authorize?"), confirmed["Location"])
        consent = self.account.get(confirmed["Location"])
        self.assertContains(consent, "noa@example.org")
        allowed = self.account.post("/oauth/authorize/decide", {"request": consent.context["key"], "decision": "allow"})
        self.assertTrue(allowed["Location"].startswith(APP_CALLBACK + "?code="))

    def test_signing_out_in_the_store_ends_the_sign_in_it_followed(self):
        self.account.post("/signin/", {"username": "dana@example.org", "password": PASSWORD})
        browser, response = self.follow(self.store, self.store.get("/console/"))
        self.assertEqual(response.wsgi_request.user, self.dana)
        self.account.post("/signin/?reauth=1", {"username": "eve@example.org", "password": PASSWORD})   # Dana waits beside Eve
        self.assertEqual(self.store.get("/").wsgi_request.user, self.dana)
        self.follow(self.store, self.store.post("/account/signout/"))
        self.assertFalse(self.store.get("/").wsgi_request.user.is_authenticated)
        self.assertIsNotNone(SignIn.objects.get(user=self.dana).ended)
        self.assertEqual(self.account.get("/").wsgi_request.user, self.eve)   # Eve did not sign out
