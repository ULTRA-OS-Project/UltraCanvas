"""The pass a ChatCube relay takes for a paid plan: who gets one, what it
says, and that a relay can check it with nothing but the published keys."""

from __future__ import annotations

import base64
import datetime as dt
import json
import time

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import padding
from cryptography.hazmat.primitives.asymmetric.rsa import RSAPublicNumbers
from django.utils import timezone

from ultrastore_portal.api import chatcube
from ultrastore_portal.billing import services as billing
from ultrastore_portal.identity import keys, provider
from ultrastore_portal.storage import services

from .test_portal import PASSWORD, User
from .test_storage import StorageCase

ERIN_S_ID = "0123456789abcdef0123456789abcdef"


def unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


class PlanPassTests(StorageCase):
    def ask(self, user=None, chatcube_id=ERIN_S_ID, **more):
        return self.client.post("/v1/chatcube/plan-pass", json.dumps({"chatcube_id": chatcube_id}), content_type="application/json",
                                headers=self.token(user or self.carl), **more)

    def paying(self, user=None, pricing="monthly"):
        self.offer()
        return self.pay(services.buy(user or self.carl, services.offers()[0], pricing))

    def test_an_account_that_pays_gets_a_pass_a_relay_can_check(self):
        order = self.paying()
        answer = self.ask()
        self.assertEqual(answer.status_code, 200, answer.content)
        self.assertIn("no-store", answer["Cache-Control"])
        body = answer.json()
        self.assertEqual((body["paid_until"], body["expires_in"]), (order.valid_until.isoformat(), 600))
        header_b64, claims_b64, signature_b64 = body["plan_pass"].split(".")
        header, claims = json.loads(unb64(header_b64)), json.loads(unb64(claims_b64))
        self.assertEqual((header["alg"], claims["iss"], claims["aud"], claims["purpose"]), ("RS256", provider.issuer(), "chatcube-relay", "chatcube_plan"))
        self.assertEqual((claims["chatcube_id"], claims["paid_until"]), (ERIN_S_ID, order.valid_until.isoformat()))
        self.assertEqual(claims["exp"] - claims["iat"], 600)
        self.assertLess(abs(claims["iat"] - time.time()), 30)
        # With the keys anybody can fetch, and nothing else - what the relay does.
        published = {key["kid"]: key for key in self.client.get("/oauth/jwks").json()["keys"]}[header["kid"]]
        public = RSAPublicNumbers(int.from_bytes(unb64(published["e"]), "big"), int.from_bytes(unb64(published["n"]), "big")).public_key()
        public.verify(unb64(signature_b64), (header_b64 + "." + claims_b64).encode(), padding.PKCS1v15(), hashes.SHA256())

    def test_the_account_has_a_name_of_its_own_for_the_relays(self):
        self.paying()
        dora = User.objects.create_user("dora@example.org", PASSWORD, name="Dora", email_verified=True)
        self.pay(services.buy(dora, services.offers()[0], "yearly"))
        sub = lambda answer: json.loads(unb64(answer.json()["plan_pass"].split(".")[1]))["sub"]
        carl, again, other = sub(self.ask()), sub(self.ask(chatcube_id="f" * 32)), sub(self.ask(dora))
        self.assertEqual(carl, again)                       # the same whichever ID it vouches for: the relay counts by it
        self.assertNotEqual(carl, other)
        # Neither the account's number nor what a service it signs in to is told.
        self.assertNotIn(str(self.carl.pk), (carl, ""))
        grant = provider.Grant.objects.filter(user=self.carl).first()
        self.assertNotEqual(carl, provider.subject(self.carl, grant.client))
        self.assertEqual(carl, chatcube.account_name(self.carl))

    def test_an_account_that_pays_for_nothing_gets_none(self):
        answer = self.ask()
        self.assertEqual((answer.status_code, answer.json()["error"]), (402, "plan_required"))
        self.assertTrue(answer.json()["url"].endswith("/storage/"))
        self.assertNotIn("plan_pass", answer.json())
        # Bought and not paid is not paid.
        self.offer()
        services.buy(self.carl, services.offers()[0], "monthly")
        self.assertEqual(self.ask().status_code, 402)

    def test_what_was_paid_back_or_ran_out_gives_none(self):
        order = self.paying()
        self.assertEqual(self.ask().status_code, 200)
        billing.refund(order, self.operator)
        self.assertEqual(self.ask().status_code, 402)
        order = self.paying()
        order.valid_until = timezone.localdate() - dt.timedelta(days=1)
        order.subscription_status = ""
        order.save()
        self.assertEqual(self.ask().status_code, 402)

    def test_who_asks_is_the_account_and_names_an_id(self):
        self.paying()
        for headers in ({}, {"Authorization": "Bearer nonsense"}):
            answer = self.client.post("/v1/chatcube/plan-pass", json.dumps({"chatcube_id": ERIN_S_ID}), content_type="application/json", headers=headers)
            self.assertEqual(answer.status_code, 401)
            self.assertIn("invalid_token", answer["WWW-Authenticate"])
        for wrong in ("", "erin", ERIN_S_ID.upper(), ERIN_S_ID + "0", 7, None):
            self.assertEqual(self.ask(chatcube_id=wrong).status_code, 400, wrong)
        answer = self.client.post("/v1/chatcube/plan-pass", "[]", content_type="application/json", headers=self.token(self.carl))
        self.assertEqual(answer.status_code, 400)
        self.assertEqual(self.client.get("/v1/chatcube/plan-pass", headers=self.token(self.carl)).status_code, 405)

    def test_passes_are_not_handed_out_without_end(self):
        self.paying()
        codes = [self.ask().status_code for _ in range(chatcube.PASSES_AN_HOUR + 2)]
        self.assertEqual(codes[-3:], [200, 429, 429])

    def test_an_identity_token_is_no_pass(self):
        """The same key signs both; `purpose` is what a relay tells them apart by."""
        self.paying()
        claims = json.loads(unb64(self.ask().json()["plan_pass"].split(".")[1]))
        self.assertEqual(claims["purpose"], chatcube.PURPOSE)
        token = keys.sign({"iss": provider.issuer(), "aud": "chatcube-relay", "sub": "x"})
        self.assertNotIn("purpose", json.loads(unb64(token.split(".")[1])))
