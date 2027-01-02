"""The payment providers behind their one interface: Stripe (paying, its
signed events, refunds, subscriptions), what ends a subscription's recurring
payment, money that is not owed, and changing the provider.

Stripe is a stand-in with its own books here (`FakeStripe`), reached through
the transport the module leaves open for it: nothing touches the network.
"""

from __future__ import annotations

import json
import time
import urllib.parse
from decimal import Decimal
from io import StringIO

from django.core import mail
from django.core.management import CommandError, call_command
from django.test import SimpleTestCase, override_settings

from ultrastore_portal.billing import providers
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payment
from ultrastore_portal.billing.providers import HandOff, Purchase, Report, skrill, stripe
from ultrastore_portal.promote.models import LedgerEntry, TopUp

from .test_billing import SKRILL, BillingCase
from .test_portal import ROOT

STRIPE = dict(PAYMENT_PROVIDER="stripe", STRIPE_SECRET_KEY="sk_test_123", STRIPE_WEBHOOK_SECRET="whsec_1", RESTRICTED_SECRET="link-secret")


class FakeStripe:
    """As much of Stripe as the portal asks: it answers a request the way
    Stripe does and remembers it."""

    def __init__(self) -> None:
        self.calls: list[tuple[str, str, dict[str, str]]] = []
        self.keys: list[str] = []
        self.subscriptions: dict[str, str] = {}
        self.invoices: dict[str, str] = {}      # invoice -> the PaymentIntent that paid it
        self.refunds: list[dict] = []
        self.endpoints: list[dict] = []
        self.down = self.refuses = ""

    def __call__(self, method, url, headers, body):
        where = urllib.parse.urlsplit(url)
        assert (where.scheme, where.netloc, headers["Authorization"]) == ("https", "api.stripe.com", "Bearer sk_test_123")
        fields = dict(urllib.parse.parse_qsl(body.decode() if body else where.query))
        self.calls.append((method, where.path, fields))
        self.keys.append(headers.get("Idempotency-Key", ""))
        if self.down and self.down in where.path:
            raise TimeoutError("timed out")
        if self.refuses and self.refuses in where.path:
            return 402, json.dumps({"error": {"type": "invalid_request_error", "message": "Insufficient funds"}})
        return self.answer(method, where.path, fields)

    def answer(self, method, path, fields):
        if (method, path) == ("POST", "/v1/checkout/sessions"):
            return 200, json.dumps({"id": "cs_1", "url": f"https://checkout.stripe.com/c/pay/{fields['client_reference_id']}"})
        if (method, path) == ("GET", "/v1/invoice_payments"):
            invoice, intent = fields.get("invoice"), fields.get("payment[payment_intent]")
            return 200, json.dumps({"data": [{"invoice": i, "status": "paid", "payment": {"type": "payment_intent", "payment_intent": p}}
                                             for i, p in self.invoices.items() if invoice == i or intent == p]})
        if (method, path) == ("POST", "/v1/refunds"):
            self.refunds.append({"id": f"re_{len(self.refunds) + 1}", "status": "succeeded", "currency": "eur", "amount": int(fields["amount"]),
                                 "payment_intent": fields["payment_intent"], "metadata": {"order": fields["metadata[order]"]}})
            return 200, json.dumps(self.refunds[-1])
        if path.startswith("/v1/subscriptions/"):
            name = path.rpartition("/")[2]
            if name not in self.subscriptions:
                return 404, json.dumps({"error": {"code": "resource_missing", "message": f"No such subscription: '{name}'"}})
            if method == "DELETE":
                self.subscriptions[name] = "canceled"
            return 200, json.dumps({"id": name, "status": self.subscriptions[name]})
        if (method, path) == ("GET", "/v1/webhook_endpoints"):
            return 200, json.dumps({"data": self.endpoints})
        return 404, json.dumps({"error": {"message": f"Unrecognized request URL ({method}: {path})"}})

    def asked(self, method: str, path: str) -> list[dict[str, str]]:
        return [fields for m, p, fields in self.calls if (m, p) == (method, path)]


@override_settings(**STRIPE)
class StripeCase(BillingCase):
    provider = STRIPE

    def setUp(self):
        super().setUp()
        self.stripe = FakeStripe()
        self.addCleanup(setattr, stripe, "api_call", stripe.api_call)
        stripe.api_call = self.stripe
        self.monthly = self.make_app(self.publisher, "org.acme.monthly", name="Monthly", pricing_model="monthly", price="4.00", currency="EUR")
        self.make_release(self.monthly)

    def event(self, name: str, thing: dict, *, secret: str = "whsec_1", age: int = 0, header: str | None = None):
        body = json.dumps({"id": "evt_1", "object": "event", "type": name, "data": {"object": thing}}).encode()
        at = int(time.time()) - age
        with self.captureOnCommitCallbacks(execute=True):
            return self.client.generic("POST", "/v1/stripe/webhook", body, content_type="application/json",
                                       headers={"Stripe-Signature": f"t={at},v1={stripe.signature(body, secret, at)},v0=ff" if header is None else header})

    def session(self, order_id: str, *, payment="pi_1", amount=1990, currency="eur", status="paid", **more) -> dict:
        return {"id": "cs_1", "object": "checkout.session", "client_reference_id": order_id, "metadata": {"order": order_id}, "payment_intent": payment,
                "invoice": None, "subscription": None, "amount_total": amount, "currency": currency, "payment_status": status,
                "customer_details": {"email": "buyer@example.org"}, **more}

    def invoice(self, order_id: str, number="in_2", *, subscription="sub_1", amount=400, reason="subscription_cycle", **more) -> dict:
        return {"id": number, "object": "invoice", "billing_reason": reason, "amount_paid": amount, "amount_due": amount, "currency": "eur",
                "customer_email": "buyer@example.org",
                "parent": {"type": "subscription_details", "subscription_details": {"subscription": subscription, "metadata": {"order": order_id}}}, **more}

    def paid(self, **more) -> dict:
        order = self.checkout()
        self.assertEqual(self.event("checkout.session.completed", self.session(order["order_id"], **more)).content, b"OK")
        return order

    def subscribed(self) -> dict:
        """A subscription in its second month: in_1 paid the first, in_2 the second."""
        order = self.checkout("org.acme.monthly")
        self.stripe.subscriptions["sub_1"] = "active"
        self.stripe.invoices.update(in_1="pi_1", in_2="pi_2")
        self.event("checkout.session.completed", self.session(order["order_id"], payment=None, invoice="in_1", subscription="sub_1", amount=400))
        self.assertEqual(self.event("invoice.paid", self.invoice(order["order_id"])).content, b"OK")
        return order

    def row(self, order: dict) -> Order:
        return Order.objects.get(public_id=order["order_id"])

    def refund(self, order: dict, **fields):
        self.sign_in("operator@example.org")
        return self.client.post(f"/operator/orders/{self.row(order).pk}/", fields, follow=True)


class PayingTests(StripeCase):
    def test_the_buyer_is_sent_to_a_page_of_stripes(self):
        order = self.checkout(language="de")
        self.assertEqual(order["environment"], "sandbox")
        page = self.client.get(f"/pay/{order['order_id']}/")
        self.assertEqual((page.status_code, page["Location"]), (303, f"https://checkout.stripe.com/c/pay/{order['order_id']}"))
        asked = self.stripe.asked("POST", "/v1/checkout/sessions")[0]
        self.assertEqual(asked, {
            "mode": "payment", "client_reference_id": order["order_id"], "metadata[order]": order["order_id"],
            "payment_intent_data[metadata][order]": order["order_id"], "payment_intent_data[description]": "Paid", "line_items[0][quantity]": "1",
            "line_items[0][price_data][currency]": "eur", "line_items[0][price_data][unit_amount]": "1990",
            "line_items[0][price_data][product_data][name]": "Paid", "line_items[0][price_data][product_data][description]": "org.acme.paid",
            "adaptive_pricing[enabled]": "false", "locale": "de",
            "success_url": f"{ROOT}/pay/{order['order_id']}/return/", "cancel_url": f"{ROOT}/pay/{order['order_id']}/cancel/"})
        # Opened again it is the same page to Stripe, so two tabs are one payment - and a new one after a payment that failed.
        self.client.get(f"/pay/{order['order_id']}/")
        self.event("checkout.session.async_payment_failed", self.session(order["order_id"], status="unpaid"))
        self.client.get(f"/pay/{order['order_id']}/")
        self.assertEqual((self.stripe.keys[0] == self.stripe.keys[1], self.stripe.keys[0] == self.stripe.keys[2]), (True, False))
        # The browser coming back proves nothing.
        self.assertContains(self.client.get(f"/pay/{order['order_id']}/return/"), "being confirmed")
        self.assertEqual(self.client.post(f"/pay/{order['order_id']}/test/", {"outcome": "paid"}).status_code, 404)

    def test_a_subscription_is_one_at_stripe(self):
        order = self.checkout("org.acme.monthly")
        self.client.get(f"/pay/{order['order_id']}/")
        asked = self.stripe.asked("POST", "/v1/checkout/sessions")[0]
        self.assertEqual((asked["mode"], asked["line_items[0][price_data][recurring][interval]"], asked["line_items[0][price_data][unit_amount]"],
                          asked["subscription_data[metadata][order]"]), ("subscription", "month", "400", order["order_id"]))
        self.assertNotIn("payment_intent_data[metadata][order]", asked)

    def test_a_stripe_that_does_not_answer_charges_nothing(self):
        order = self.checkout()
        for trouble in ("down", "refuses"):
            setattr(self.stripe, trouble, "/v1/checkout")
            with self.assertLogs("ultrastore_portal.web.pay", "ERROR") as said:
                page = self.client.get(f"/pay/{order['order_id']}/")
            self.assertContains(page, "Nothing was charged", status_code=502)
            self.assertNotContains(page, "Insufficient", status_code=502)   # Stripe's words are the log's
            self.assertIn("Stripe did not answer" if trouble == "down" else "Insufficient", said.output[0])
            setattr(self.stripe, trouble, "")

    def test_only_stripes_signed_event_pays_an_order(self):
        order = self.checkout()
        done = self.session(order["order_id"])
        for wrong in (dict(secret="whsec_other"), dict(age=301), dict(age=-400), dict(header=""), dict(header="t=1,v1=" + "0" * 64), dict(header="t=x,v1=é")):
            answer = self.event("checkout.session.completed", done, **wrong)
            self.assertEqual((answer.status_code, answer.json()["error"]), (400, "bad_signature"), wrong)
        self.assertEqual(self.order_json(order)["status"], "open")
        # An event signed with the old and the new secret, while it is changed.
        body = json.dumps({"type": "checkout.session.completed", "data": {"object": done}}).encode()
        at = int(time.time())
        header = f"t={at},v1={stripe.signature(body, 'whsec_old', at)},v1={stripe.signature(body, 'whsec_1', at)}"
        with self.captureOnCommitCallbacks(execute=True):
            self.assertEqual(self.client.generic("POST", "/v1/stripe/webhook", body, headers={"Stripe-Signature": header}).content, b"OK")
        state = self.order_json(order)
        self.assertEqual((state["status"], state["receipt_no"], mail.outbox[-1].to), ("paid", 1, ["buyer@example.org"]))
        self.assertEqual(self.row(order).provider_transaction, "pi_1")
        self.event("checkout.session.completed", done)   # its repeat
        self.assertEqual((Payment.objects.count(), self.stripe.refunds), (1, []))

    def test_another_amount_is_noted_and_not_repeated(self):
        order = self.checkout()
        for wrong in (dict(amount=100), dict(currency="usd")):
            with self.assertLogs("ultrastore_portal", "WARNING"):
                self.assertEqual(self.event("checkout.session.completed", self.session(order["order_id"], **wrong)).status_code, 200)   # repeating it changes nothing
        self.assertEqual(self.order_json(order)["status"], "pending")
        self.assertIn("amount mismatch: the provider reports 1.00 EUR", self.row(order).notes)

    def test_a_payment_that_takes_its_time(self):
        order = self.checkout()
        self.event("checkout.session.completed", self.session(order["order_id"], status="unpaid"))
        self.assertEqual(self.order_json(order)["status"], "pending")
        self.event("checkout.session.async_payment_succeeded", self.session(order["order_id"], status="unpaid"))
        self.assertEqual(self.order_json(order)["status"], "paid")
        self.event("checkout.session.expired", self.session(order["order_id"], status="unpaid"))   # another page of the same order
        self.assertEqual(self.order_json(order)["status"], "paid")
        left = self.checkout()
        self.event("checkout.session.expired", self.session(left["order_id"], payment=None, status="unpaid"))
        self.assertEqual(self.order_json(left)["status"], "cancelled")

    def test_what_is_not_the_stores_is_left_alone(self):
        for name, thing in (("checkout.session.completed", {"metadata": {}, "payment_status": "paid"}), ("customer.created", {"id": "cus_1"}),
                            ("invoice.paid", {"id": "in_9", "billing_reason": "manual", "parent": None}), ("customer.subscription.deleted", {"id": "sub_9"}),
                            ("checkout.session.completed", self.session("no-such-order")), ("refund.created", {"id": "re_9", "payment_intent": "pi_9", "amount": 1})):
            self.assertEqual(self.event(name, thing).content, b"OK", name)
        self.assertEqual((Order.objects.count(), self.stripe.refunds), (0, []))

    def test_paid_twice_goes_back_once(self):
        order = self.paid()
        second = self.session(order["order_id"], payment="pi_2")
        self.event("checkout.session.completed", second)
        self.event("checkout.session.completed", second)
        self.event("refund.created", self.stripe.refunds[0])
        self.assertEqual([(r["payment_intent"], r["amount"]) for r in self.stripe.refunds], [("pi_2", 1990)])
        self.assertIn("payment pi_2 of 19.90 EUR, paid a second time: given back", self.row(order).notes)
        state = self.order_json(order)
        self.assertEqual((state["status"], len(state["payments"]), "refunded" in state), ("paid", 1, False))

    def test_a_basket_is_one_payment(self):
        from ultrastore_portal.shops.models import Checkout
        both = [billing.create_order("org.acme.paid", checkout=None) for _ in range(2)]
        basket = Checkout.objects.create(currency="EUR", total=Decimal("39.80"), payer_email="buyer@example.org")
        Order.objects.filter(pk__in=[o.pk for o in both]).update(checkout=basket)
        self.assertEqual(self.client.get(f"/pay/{basket.public_id}/")["Location"], f"https://checkout.stripe.com/c/pay/{basket.public_id}")
        self.assertEqual(self.stripe.asked("POST", "/v1/checkout/sessions")[0]["line_items[0][price_data][unit_amount]"], "3980")
        self.event("checkout.session.completed", self.session(basket.public_id, amount=3980))
        self.assertEqual(list(Order.objects.values_list("status", "provider_transaction")), [("paid", "pi_1")] * 2)
        # One of its orders goes back: its own part of the payment, and the other one stands.
        billing.refund(both[0], None)
        self.event("refund.created", self.stripe.refunds[0])
        self.assertEqual([r["amount"] for r in self.stripe.refunds], [1990])
        self.assertEqual(sorted(Order.objects.values_list("status", "refunded")), [("paid", Decimal("0.00")), ("refunded", Decimal("19.90"))])
        # The bank takes the rest: each order loses what was left of its own.
        with self.assertLogs("ultrastore_portal", "WARNING"):   # a part of a basket's payment: whose it was the provider does not know
            self.event("refund.created", {"id": "re_7", "payment_intent": "pi_1", "amount": 500, "currency": "eur", "status": "succeeded"})
        self.event("charge.dispute.closed", {"payment_intent": "pi_1", "status": "lost", "amount": 1990, "currency": "eur"})
        self.assertEqual(sorted(Payment.objects.filter(kind="chargeback").values_list("order_id", "amount")), [(both[1].pk, Decimal("19.90"))])


class SubscriptionTests(StripeCase):
    def test_it_is_renewed_and_fails_and_ends(self):
        order = self.checkout("org.acme.monthly")
        first = self.invoice(order["order_id"], "in_1", reason="subscription_create")
        # The invoice and the session tell of the same payment, in either order.
        self.event("invoice.paid", first)
        self.event("checkout.session.completed", self.session(order["order_id"], payment=None, invoice="in_1", subscription="sub_1", amount=400))
        self.assertEqual([p["kind"] for p in self.order_json(order)["payments"]], ["sale"])
        self.assertEqual((self.row(order).rec_payment_id, self.row(order).provider_transaction), ("sub_1", "in_1"))
        until = self.row(order).paid_until
        self.event("invoice.paid", self.invoice(order["order_id"]))
        self.event("invoice.paid", self.invoice(order["order_id"]))
        state = self.order_json(order)
        self.assertEqual((state["paid_until"], [p["kind"] for p in state["payments"]]), (billing.add_cycle(until, "month").isoformat(), ["sale", "renewal"]))
        self.event("invoice.payment_failed", self.invoice(order["order_id"], "in_3"))
        self.assertEqual(self.order_json(order)["subscription_status"], "failing")
        with self.assertLogs("ultrastore_portal", "WARNING"):
            self.event("invoice.paid", self.invoice(order["order_id"], "in_3", amount=999))
        self.assertIn("renewal in_3: the provider reports 9.99 EUR, not 4.00 EUR", self.row(order).notes)
        self.event("customer.subscription.deleted", {"id": "sub_1", "metadata": {"order": order["order_id"]}, "cancellation_details": {"reason": "payment_failed"}})
        self.assertEqual(self.order_json(order)["subscription_status"], "cancelled")
        self.assertEqual(self.row(order).cancelled_by, "provider")
        self.assertIn("ended at the provider (payment_failed)", self.row(order).notes)

    def test_events_of_one_that_was_never_paid(self):
        """Its end is no error, or Stripe sends it for days; a renewal that
        overtook the first payment comes again until that one is here."""
        order = self.checkout("org.acme.monthly")
        self.assertEqual(self.event("customer.subscription.deleted", {"id": "sub_1", "metadata": {"order": order["order_id"]}}).content, b"OK")
        self.assertEqual(self.event("invoice.payment_failed", self.invoice(order["order_id"])).content, b"OK")
        self.assertEqual(self.event("invoice.paid", self.invoice(order["order_id"])).status_code, 409)
        self.assertEqual((self.order_json(order)["status"], self.row(order).subscription_status, Payment.objects.count()), ("open", "", 0))

    def test_the_buyer_cancels(self):
        order = self.subscribed()
        url = f"/v1/orders/{order['order_id']}/subscription/cancel?secret={order['secret']}"
        self.stripe.down = "/v1/subscriptions"
        self.assertEqual((self.client.post(url).status_code, self.row(order).subscription_status), (502, "active"))
        self.stripe.down = ""
        self.assertEqual(self.client.post(url).json()["subscription_status"], "cancelled")
        self.assertEqual(self.stripe.subscriptions, {"sub_1": "canceled"})
        self.event("customer.subscription.deleted", {"id": "sub_1", "metadata": {"order": order["order_id"]}})
        self.assertNotIn("ended at the provider", self.row(order).notes)   # the store asked for it
        # Charged just before it ended: the period is the buyer's, and it stays the last.
        self.event("invoice.paid", self.invoice(order["order_id"], "in_3"))
        self.assertEqual((self.row(order).subscription_status, len(self.order_json(order)["payments"])), ("cancelled", 3))

    def test_a_full_refund_ends_the_recurring_payment(self):
        order = self.subscribed()
        self.assertContains(self.refund(order, amount="1.00"), "The refund is made.")   # a part: it goes on
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.order_json(order)["status"]), ("active", "paid"))
        self.assertContains(self.refund(order), "The refund is made.")
        self.assertEqual([(r["payment_intent"], r["amount"]) for r in self.stripe.refunds], [("pi_2", 100), ("pi_2", 300)])   # the running period
        state = self.order_json(order)
        self.assertEqual((state["status"], state["refunded"], state["revoked_reason"], state["subscription_status"]), ("refunded", "4.00", "refund", "cancelled"))
        self.assertEqual(self.row(order).cancelled_by, "refund")
        self.assertEqual(self.stripe.subscriptions, {"sub_1": "canceled"})
        self.assertFalse(self.row(order).recurring_end_due)
        # The month before can go back too, and nothing more than was paid.
        self.assertContains(self.refund(order), "The refund is made.")
        self.assertEqual(self.stripe.refunds[-1]["payment_intent"], "pi_1")
        self.refund(order)
        self.assertEqual((len(self.stripe.refunds), self.order_json(order)["refunded"]), (3, "8.00"))

    def test_the_operator_may_leave_it_running(self):
        order = self.subscribed()
        self.refund(order, revoke="no")
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.order_json(order)["status"]), ("active", "paid"))
        other = self.subscribed()
        self.refund(other, amount="1.00", revoke="yes")
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.order_json(other)["status"]), ("canceled", "refunded"))

    def test_a_provider_that_does_not_end_it_is_asked_every_day(self):
        order = self.subscribed()
        self.stripe.down = "/v1/subscriptions"
        with self.assertLogs("ultrastore_portal.billing.services", "WARNING"):
            page = self.refund(order)
        self.assertContains(page, "The refund is made.")
        self.assertContains(page, "The buyer may still be charged")
        self.assertContains(self.client.get("/operator/"), "Buyers who may still be charged")
        self.assertEqual((self.order_json(order)["status"], self.row(order).recurring_end_due), ("refunded", True))
        out = StringIO()
        with self.assertLogs("ultrastore_portal.billing.services", "WARNING"):
            call_command("money", "maintain", stdout=out)
            self.assertContains(self.refund(order, action="end_recurring"), "Stripe did not answer")
        self.assertIn("0 recurring payment(s) ended, 1 still to be ended", out.getvalue())
        self.stripe.down = ""
        call_command("money", "maintain", stdout=out)
        self.assertIn("1 recurring payment(s) ended, 0 still to be ended", out.getvalue())
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.row(order).recurring_end_due), ("canceled", False))
        self.assertNotContains(self.client.get("/operator/"), "Buyers who may still be charged")

    def test_a_renewal_after_the_refund_goes_back(self):
        order = self.subscribed()
        self.stripe.down = "/v1/subscriptions"
        with self.assertLogs("ultrastore_portal.billing.services", "WARNING"):
            self.refund(order)
        self.stripe.down = ""
        self.stripe.invoices["in_3"] = "pi_3"
        self.event("invoice.paid", self.invoice(order["order_id"], "in_3"))
        self.event("invoice.paid", self.invoice(order["order_id"], "in_3"))
        self.assertEqual([r["payment_intent"] for r in self.stripe.refunds], ["pi_2", "pi_3"])
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.row(order).recurring_end_due), ("canceled", False))
        self.assertEqual(len(self.order_json(order)["payments"]), 3)

    def test_a_second_subscription_for_one_order_is_ended(self):
        order = self.subscribed()
        self.stripe.subscriptions["sub_2"] = "active"
        self.stripe.invoices["in_8"] = "pi_8"
        self.event("checkout.session.completed", self.session(order["order_id"], payment=None, invoice="in_8", subscription="sub_2", amount=400))
        self.assertEqual((self.stripe.subscriptions, [r["payment_intent"] for r in self.stripe.refunds]), ({"sub_1": "active", "sub_2": "canceled"}, ["pi_8"]))
        self.event("customer.subscription.deleted", {"id": "sub_2", "metadata": {"order": order["order_id"]}})
        self.assertEqual(self.row(order).subscription_status, "active")   # the first one runs

    def test_a_dispute_ends_the_charging_and_a_lost_one_takes_the_licence(self):
        order = self.subscribed()
        dispute = {"payment_intent": "pi_2", "amount": 400, "currency": "eur", "reason": "fraudulent"}
        self.event("charge.dispute.created", {**dispute, "status": "warning_needs_response"})   # an inquiry: nothing was taken
        self.assertEqual(self.stripe.subscriptions["sub_1"], "active")
        self.event("charge.dispute.created", {**dispute, "status": "needs_response"})
        self.assertEqual((self.stripe.subscriptions["sub_1"], self.order_json(order)["status"], self.row(order).subscription_status), ("canceled", "paid", "cancelled"))
        self.event("charge.dispute.closed", {**dispute, "status": "won"})
        self.assertEqual(self.order_json(order)["status"], "paid")
        for _ in range(2):
            self.event("charge.dispute.closed", {**dispute, "status": "lost"})
        state = self.order_json(order)
        self.assertEqual((state["status"], state["refunded"], [p["kind"] for p in state["payments"]]), ("chargeback", "4.00", ["sale", "renewal", "chargeback"]))

    def test_a_refund_made_in_stripes_dashboard_is_taken_in(self):
        order = self.subscribed()
        given = {"id": "re_77", "payment_intent": "pi_2", "amount": 400, "currency": "eur", "status": "succeeded", "metadata": {}, "reason": "requested_by_customer"}
        self.stripe.down = "/v1/invoice_payments"
        self.assertEqual(self.event("refund.created", given).status_code, 503)   # Stripe has to say what it paid: the event comes again
        self.stripe.down = ""
        for _ in range(2):
            self.assertEqual(self.event("refund.created", given).content, b"OK")
        state = self.order_json(order)
        self.assertEqual((state["status"], state["refunded"], self.stripe.subscriptions["sub_1"]), ("refunded", "4.00", "canceled"))
        self.event("refund.failed", {**given, "status": "failed", "failure_reason": "expired_or_canceled_card"})
        self.assertIn("refund re_77 of 4.00 EUR did not arrive (expired_or_canceled_card)", self.row(order).notes)


class RefundTests(StripeCase):
    def test_a_refund_sent_twice_is_one_to_stripe(self):
        order = self.paid()
        self.stripe.refuses = "/v1/refunds"
        page = self.refund(order, amount="5.00", once="a1")
        self.assertContains(page, "Stripe refused: Insufficient funds")
        self.assertEqual(self.order_json(order)["status"], "paid")
        self.stripe.refuses = ""
        self.refund(order, amount="5.00", once="a1", note="late")
        self.event("refund.created", self.stripe.refunds[0])   # its own event
        asked = self.stripe.asked("POST", "/v1/refunds")[-1]
        self.assertEqual(asked, {"payment_intent": "pi_1", "amount": "500", "metadata[order]": order["order_id"], "metadata[note]": "late"})
        self.assertEqual(self.stripe.keys[-2], f"refund-{order['order_id']}-a1")
        self.assertEqual([(p.kind, p.amount, p.provider_transaction) for p in Payment.objects.order_by("pk")],
                         [("sale", Decimal("19.90"), "pi_1"), ("refund", Decimal("5.00"), "re_1")])
        self.assertContains(self.refund(order, amount="15.00"), "14.90 EUR left")
        self.assertContains(self.refund(order, amount="1.005"), "not a number")


class ChangingTheProviderTests(StripeCase):
    """Sold through Skrill before, through Stripe now."""

    @override_settings(**SKRILL)
    def skrills(self) -> dict:
        order = self.checkout("org.acme.monthly")
        self.report(order["order_id"], amount="4.00", rec_payment_id="REC1")
        return order

    def test_a_subscription_goes_on_where_it_began(self):
        order = self.skrills()
        with override_settings(**{**SKRILL, **STRIPE}):
            self.assertEqual(self.report(order["order_id"], amount="4.00", url="/v1/skrill/recurring", mb_transaction_id="900101", rec_payment_id="REC1").content, b"OK")
            self.assertEqual([p["kind"] for p in self.order_json(order)["payments"]], ["sale", "renewal"])
            # Stripe's word on an order Skrill was paid for counts for nothing.
            self.stripe.invoices["900101"] = "pi_2"
            self.event("charge.dispute.closed", {"payment_intent": "pi_2", "status": "lost", "amount": 400, "currency": "eur"})
            self.assertEqual(self.event("customer.subscription.deleted", {"id": "sub_1", "metadata": {"order": order["order_id"]}}).status_code, 200)   # or it comes for days
            self.assertEqual((self.order_json(order)["subscription_status"], self.row(order).notes), ("active", ""))
            self.answers += ["<response><sid>s1</sid></response>", "<response><mb_transaction_id>900200</mb_transaction_id><status>2</status></response>",
                             "<response><result>OK</result></response>"]
            self.assertContains(self.refund(order), "The refund is made.")
        self.assertEqual([(url.rpartition("/")[2], fields["action"]) for url, fields in self.calls],
                         [("refund.pl", "prepare"), ("refund.pl", "refund"), ("query.pl", "cancel_rec_payment")])
        self.assertEqual((self.order_json(order)["subscription_status"], self.stripe.calls[1:]), ("cancelled", []))

    def test_an_open_order_is_paid_through_the_new_one(self):
        with override_settings(**SKRILL):
            order, pending = self.checkout(), self.checkout()
            self.report(pending["order_id"], status="0")
        self.assertEqual(self.client.get(f"/pay/{order['order_id']}/").status_code, 303)
        self.assertEqual(self.row(order).provider, "stripe")
        self.assertContains(self.client.get(f"/pay/{pending['order_id']}/"), "being confirmed", status_code=409)   # or it would be paid twice
        # Paid on Skrill's page after all, still open in another tab: Skrill has the money, so the order is Skrill's.
        with override_settings(**{**SKRILL, **STRIPE}):
            self.report(order["order_id"])
        self.assertEqual((self.row(order).provider, self.row(order).status), ("skrill", "paid"))

    def test_a_provider_without_settings_has_no_address(self):
        self.assertEqual(self.client.post("/v1/skrill/status", {}).status_code, 404)
        with override_settings(**SKRILL, STRIPE_SECRET_KEY=""):
            self.assertEqual(self.event("customer.created", {}).status_code, 404)

    def test_skrill_that_does_not_answer_is_said(self):
        order = self.skrills()

        def silent(url, fields):
            raise OSError("connection refused")
        skrill.api_call = silent
        with override_settings(**SKRILL):
            self.assertContains(self.refund(order), "Skrill did not answer: connection refused")
        self.assertEqual(self.order_json(order)["status"], "paid")


class TopUpTests(StripeCase):
    def test_a_balance_is_paid_into(self):
        with override_settings(PROMOTE=True, PROMOTE_TOPUPS=True, PROMOTE_CURRENCY="EUR"):
            self.sign_in("dev@example.org")
            self.client.post("/promote/balance/", {"amount": "25.00"})
            made = TopUp.objects.get()
            self.assertEqual(self.client.get(f"/promote/topup/{made.public_id}/").status_code, 303)
            asked = self.stripe.asked("POST", "/v1/checkout/sessions")[0]
            self.assertEqual((asked["client_reference_id"], asked["success_url"], asked["customer_email"]),
                             (made.public_id, f"{ROOT}/promote/topup/{made.public_id}/return/", "dev@example.org"))
            paid = self.session(made.public_id, amount=2500)
            for payment in ("pi_1", "pi_1", "pi_2", "pi_2"):
                self.event("checkout.session.completed", {**paid, "payment_intent": payment})
            with self.assertLogs("ultrastore_portal.promote.services", "WARNING"):
                self.event("charge.dispute.closed", {"payment_intent": "pi_1", "status": "lost", "amount": 2500, "currency": "eur"})
        made.refresh_from_db()
        self.assertEqual((made.status, LedgerEntry.objects.get().amount, [r["payment_intent"] for r in self.stripe.refunds]), ("paid", Decimal("25.00"), ["pi_2"]))
        self.assertEqual(made.note, "paid a second time, payment pi_2: given back; chargeback 25.00 EUR")


@override_settings(**STRIPE)
class SetUpTests(StripeCase):
    def test_the_set_up_is_looked_at(self):
        def said() -> str:
            out = StringIO()
            try:
                call_command("money", "provider", stdout=out)
            except CommandError as wrong:
                return str(wrong)
            return out.getvalue().strip()
        address = ROOT + "/v1/stripe/webhook"
        self.assertEqual(said(), f"Stripe: the webhook endpoint {address} is not there")
        self.stripe.endpoints = [{"url": address, "status": "disabled", "enabled_events": ["*"]}]
        self.assertIn("switched off", said())
        self.stripe.endpoints = [{"url": address, "status": "enabled", "enabled_events": [name for name in stripe.EVENTS if name != "invoice.paid"]}]
        self.assertEqual(said(), "Stripe: the webhook endpoint does not send invoice.paid")
        self.stripe.endpoints[0]["enabled_events"].append("invoice.paid")
        self.assertEqual(said(), "The store sells through Stripe (no real money), and it is set up")
        self.stripe.down = "/v1/webhook"
        self.assertIn("Stripe did not answer", said())
        with override_settings(STRIPE_WEBHOOK_SECRET=""):
            self.assertEqual(said(), "Stripe: not set: ULTRASTORE_PORTAL_STRIPE_WEBHOOK_SECRET")
            self.assertEqual(billing.missing_settings(), ["ULTRASTORE_PORTAL_STRIPE_WEBHOOK_SECRET"])
        with override_settings(PAYMENT_PROVIDER=""):
            self.assertIn("sells nothing", said())


class InterfaceTests(SimpleTestCase):
    def test_every_provider_has_the_whole_of_it(self):
        for key, provider in providers.PROVIDERS.items():
            self.assertEqual(provider.key, key)
            self.assertTrue(provider.name and provider.takes)
            for what in ("hand_off", "refund", "end_recurring"):
                self.assertIsNot(getattr(type(provider), what), getattr(providers.Provider, what), f"{key}: {what}")

    @override_settings(**STRIPE)
    def test_amounts_are_in_the_currencys_smallest_unit(self):
        for amount, currency, units in (("19.90", "EUR", "1990"), ("500", "JPY", "500"), ("1.5", "KWD", "1500"), ("5", "ISK", "500")):
            self.assertEqual(stripe.minor(Decimal(amount), currency), units)
            self.assertEqual(stripe.major(int(units), currency), Decimal(amount))
        with self.assertRaises(providers.ProviderError):
            stripe.minor(Decimal("0.5"), "JPY")

    @override_settings(**STRIPE)
    def test_the_language_of_the_payment_page(self):
        seen = []

        def answer(method, url, headers, body):
            seen.append(dict(urllib.parse.parse_qsl(body.decode()))["locale"])
            return 200, json.dumps({"url": "https://checkout.stripe.com/x"})
        self.addCleanup(setattr, stripe, "api_call", stripe.api_call)
        stripe.api_call = answer
        for language in ("de", "de-AT", "pt-BR", "pt_br", "zh", "no", "hi", "xx", ""):
            to = providers.get("stripe").hand_off(Purchase("r", Decimal("1"), "EUR", "n", "d", "https://a/r", "https://a/c", language=language))
            self.assertEqual(to, HandOff("https://checkout.stripe.com/x"))
        self.assertEqual(seen, ["de", "de", "pt-BR", "pt-BR", "zh", "nb", "hi-IN", "auto", "auto"])
        with self.assertRaisesMessage(providers.ProviderError, "differs"):
            providers.get("stripe").hand_off(Purchase("r", Decimal("1"), "EUR", "n", "d", "https://a/r", "https://a/c", cycle="month", renewal=Decimal("2")))

    def test_skrill_and_stripe_read_the_same_words(self):
        with override_settings(**SKRILL):
            fields = {"transaction_id": "o1", "mb_transaction_id": "9", "mb_amount": "4.00", "mb_currency": "EUR", "status": "2", "rec_payment_id": "R"}
            fields["md5sig"] = skrill.status_signature("4711", "o1", "the secret word", "4.00", "EUR", "2")
            self.assertEqual(skrill.read(fields, later=True), Report(Report.RENEWED, "skrill", "o1", "9", Decimal("4.00"), "EUR", "R"))
            with self.assertRaises(providers.BadSignature):
                skrill.read({**fields, "md5sig": "é"})
