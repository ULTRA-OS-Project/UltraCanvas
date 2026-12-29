"""What an account bought, for the UltraStore application (api/purchases.py):
the list with the licences, and an order of nobody's made the account's."""

from __future__ import annotations

from unittest import mock

from django.core.cache import cache
from django.utils import timezone

from ultrastore_portal.accounts.models import User
from ultrastore_portal.api import purchases
from ultrastore_portal.billing import licence
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant
from ultrastore_portal.store.models import AuditEntry

from .test_billing import BillingCase
from .test_portal import PASSWORD


class PurchaseTests(BillingCase):
    def setUp(self):
        super().setUp()
        cache.clear()
        self.kim = User.objects.create_user("kim@example.net", PASSWORD, name="Kim", email_verified=True)
        self.lee = User.objects.create_user("lee@example.net", PASSWORD, name="Lee", email_verified=True)

    def bearer(self, user, scope: str = "openid purchases") -> dict:
        grant = Grant.objects.create(user=user, client=Client.objects.get(client_id="ultraaccount"), scope=scope, auth_time=timezone.now())
        return {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}

    def bought(self, buyer=None, email: str = "", paid: bool = True, app_id: str = "org.acme.paid") -> Order:
        order = billing.create_order(app_id, buyer=buyer, email=email)
        if paid:
            billing.apply(billing.test_report(order))
            order.refresh_from_db()
        return order

    def read(self, user, query: str = "") -> dict:
        response = self.client.get("/v1/purchases" + query, headers=self.bearer(user))
        self.assertEqual(response.status_code, 200, response.content[:300])
        self.assertIn("no-store", response["Cache-Control"])
        return response.json()

    def claim(self, user, order: Order, **changed):
        return self.client.post("/v1/purchases", {"order_id": order.public_id, "secret": order.secret, **changed}, content_type="application/json", headers=self.bearer(user))

    def refused(self, response, status: int, code: str):
        self.assertEqual((response.status_code, response.json()["error"]), (status, code))

    def test_another_machine_gets_the_licence_and_what_it_needs_to_use_it(self):
        order = self.bought(self.kim)
        self.bought(self.kim, paid=False)
        self.bought(self.lee)
        got = self.read(self.kim)
        self.assertEqual((len(got["purchases"]), got["next"]), (1, ""))
        purchase = got["purchases"][0]
        self.assertEqual({k: purchase[k] for k in ("order_id", "app", "name", "kind", "seller", "amount", "currency", "status", "cycle", "valid_until", "revoked")},
                         {"order_id": order.public_id, "app": "org.acme.paid", "name": "Paid", "kind": "app", "seller": self.publisher.name, "amount": "19.90",
                          "currency": "EUR", "status": "paid", "cycle": "", "valid_until": "", "revoked": False})
        self.assertEqual(licence.verify(purchase["licence"], self.catalog()["licence_key"])["licence"], order.licence_id)
        # With the secret the machine asks for the order as the one that bought it does.
        self.assertEqual(self.order_json(purchase)["licence_id"], order.licence_id)

    def test_a_licence_taken_back_is_not_handed_out(self):
        order = self.bought(self.kim)
        billing.refund(order, None)
        purchase = self.read(self.kim)["purchases"][0]
        self.assertEqual((purchase["status"], purchase["revoked"], purchase["licence"]), ("refunded", True, ""))
        # A refund in part may take it back while the order stays paid.
        other = self.bought(self.kim)
        billing.refund(other, None, amount="1.00", revoke=True)
        purchase = self.read(self.kim)["purchases"][0]
        self.assertEqual((purchase["order_id"], purchase["revoked"], purchase["licence"]), (other.public_id, True, ""))

    def test_what_was_bought_signed_out_with_the_accounts_address_is_there(self):
        self.bought(email="Kim@Example.net")
        self.bought(self.lee, email="kim@example.net")   # another account's, whatever address it gave
        self.assertEqual((len(self.read(self.kim)["purchases"]), len(self.read(self.lee)["purchases"])), (1, 1))

    def test_a_long_list_comes_in_pages(self):
        orders = [self.bought(self.kim) for _ in range(5)]
        foreign = self.bought(self.lee)
        with mock.patch.object(purchases, "PAGE", 2):
            seen, after = [], ""
            for _ in range(3):
                page = self.read(self.kim, f"?before={after}" if after else "")
                seen += [p["order_id"] for p in page["purchases"]]
                after = page["next"]
            self.assertEqual((seen, after), ([o.public_id for o in reversed(orders)], ""))
        self.refused(self.client.get(f"/v1/purchases?before={foreign.public_id}", headers=self.bearer(self.kim)), 400, "bad_request")

    def test_an_order_of_nobodys_becomes_the_accounts_by_its_secret(self):
        order = self.bought(email="old@example.net")
        self.assertEqual(self.read(self.kim)["purchases"], [])
        self.refused(self.claim(self.kim, order, secret="wrong"), 404, "no_such_order")
        self.refused(self.claim(self.kim, order, secret=None), 404, "no_such_order")
        self.refused(self.claim(self.kim, self.bought(paid=False)), 409, "not_paid")
        answer = self.claim(self.kim, order)
        self.assertEqual((answer.status_code, answer.json()["purchase"]["order_id"]), (200, order.public_id))
        self.assertEqual(self.claim(self.kim, order).status_code, 200)   # said again: nothing new
        self.assertEqual(AuditEntry.objects.filter(action="order.claim").count(), 1)
        self.assertEqual(len(self.read(self.kim)["purchases"]), 1)
        self.refused(self.claim(self.lee, order), 409, "taken")
        order.refresh_from_db()
        self.assertEqual(order.buyer, self.kim)

    def test_who_may_ask(self):
        self.refused(self.client.get("/v1/purchases"), 401, "sign_in_required")
        self.refused(self.client.get("/v1/purchases", headers={"Authorization": "Bearer nonsense"}), 401, "invalid_token")
        self.refused(self.client.get("/v1/purchases", headers=self.bearer(self.kim, "openid affiliate")), 403, "insufficient_scope")
        self.refused(self.client.post("/v1/purchases", "[]", content_type="application/json", headers=self.bearer(self.kim)), 400, "bad_request")
        self.client.force_login(self.kim)
        self.refused(self.client.get("/v1/purchases"), 401, "sign_in_required")   # a browser's session is no token
