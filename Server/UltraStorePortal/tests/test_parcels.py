"""What a buyer is told of a parcel on its way (shops/progress.py): the mail
at every step, the seller's tracking link, and the news in the UltraStore
app (api/parcels.py)."""

from __future__ import annotations

import datetime as dt
from decimal import Decimal as D

from django.core import mail
from django.core.cache import cache
from django.db import connection
from django.db.migrations.executor import MigrationExecutor
from django.test import SimpleTestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts.models import User
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Payment
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant
from ultrastore_portal.shops import progress, services
from ultrastore_portal.shops.models import Checkout, Delivery

from .test_portal import PASSWORD
from .test_shops import ShopCase

LINK = "https://www.dhl.de/de/privatkunden/pakete-empfangen/verfolgen.html?piececode=JD1&lang=de"


class LinkTests(SimpleTestCase):
    def test_the_address_of_the_carriers_page(self):
        self.assertEqual(progress.tracking_link(f"  {LINK} "), LINK)
        self.assertEqual(progress.tracking_link("gls-group.eu/track/12"), "https://gls-group.eu/track/12")
        self.assertEqual(progress.tracking_link(""), "")

    def test_what_is_no_link_to_a_carrier(self):
        for wrong in ("http://www.dhl.de/x", "javascript:alert(1)", "JD0146 0000", "https://", "https://dhl", "https://dhl.de@evil.example/x", "https://10.0.0.1/x",
                      "https://[::1]/x", "ftp://dhl.de/x", "https://dhl.de/a b", "https://dhl.de/\nx", "https://dhl.de/" + "x" * 600):
            with self.assertRaises(ValueError, msg=wrong):
                progress.tracking_link(wrong)


class ParcelCase(ShopCase):
    def setUp(self):
        super().setUp()
        cache.clear()
        self.make_product(self.acme, "goods", "org.acme.lamp", "Lamp & Shade", "40.00", genre="home", stock=20)
        self.kim = User.objects.create_user("kim@example.net", PASSWORD, name="Kim", email_verified=True)
        self.sign_in("dev@example.org")

    def sold(self, buyer=None, email: str = "kim@example.net", quantity: int = 1) -> Delivery:
        checkout = Checkout.objects.create(total=D("40.00") * quantity, currency="EUR", payer_email=email, name="Kim", street="Way 1", postcode="10115",
                                           city="Berlin", country="DE")
        order = billing.create_order("org.acme.lamp", email=email, checkout=checkout, buyer=buyer, quantity=quantity)
        self.post(f"/pay/{checkout.public_id}/test/", {"outcome": "paid"})
        mail.outbox.clear()
        return Delivery.objects.get(order=order)

    def step(self, delivery: Delivery, action: str, **fields) -> str:
        """What the seller's page says after it."""
        self.post(f"/console/deliveries/{delivery.pk}/{action}/", fields)
        delivery.refresh_from_db()
        return self.client.get("/console/deliveries/").content.decode()

    def told(self) -> list[tuple]:
        out = [(m.to[0], m.subject.removeprefix("UltraStore: ")) for m in mail.outbox]
        return out


class MailTests(ParcelCase):
    def test_the_buyer_is_told_at_every_step(self):
        delivery = self.sold(quantity=2)
        page = self.step(delivery, "ship", carrier="DHL", tracking="JD1", link=LINK)
        self.assertIn("Marked sent. The buyer is told.", page)
        self.assertEqual(self.told(), [("kim@example.net", "your Lamp & Shade is on its way")])
        text = mail.outbox[0].body
        for part in ("sent 2 x Lamp & Shade on", "with DHL\nto Kim, Way 1, 10115 Berlin, DE.", "Tracking number: JD1", f"Follow it at dhl.de:\n{LINK}\n",
                     f"/orders/{delivery.order.public_id}/?secret={delivery.order.secret}"):
            self.assertIn(part, text)
        self.assertNotIn("UltraStore app", text)                                            # nobody's account: there is only the mail
        self.step(delivery, "delivered")
        self.assertEqual(self.told()[1:], [("kim@example.net", "your Lamp & Shade was delivered")])
        self.assertIn("It did not arrive, or something is wrong with it? Write to", mail.outbox[1].body)
        self.assertIn("You can ask for a return within 14 days", mail.outbox[1].body)
        services.request_return(Delivery.objects.get(pk=delivery.pk), "Too bright.")
        self.assertEqual(len(mail.outbox), 2)                                               # the buyer's own step is no news to them
        self.step(delivery, "returned")
        self.assertEqual(self.told()[2:], [("kim@example.net", "your Lamp & Shade is back and refunded")])
        self.assertIn("80.00 EUR were refunded", mail.outbox[2].body)

    def test_a_link_that_comes_later_is_mailed_and_the_same_one_is_not(self):
        delivery = self.sold()
        self.assertIn("Add a tracking link", self.step(delivery, "ship"))
        self.assertIn("The seller gave no tracking link. If one comes, you get another mail.", mail.outbox[0].body)
        page = self.step(delivery, "track", link=LINK)
        self.assertIn("The tracking is saved. The buyer is told.", page)
        self.assertIn("Change the tracking", page)
        self.assertEqual(self.told()[1:], [("kim@example.net", "follow your Lamp & Shade on its way")])
        self.assertIn(LINK, mail.outbox[1].body)
        self.step(delivery, "track", link=LINK)
        self.assertEqual(len(mail.outbox), 2)
        self.assertIn("The tracking is taken off.", self.step(delivery, "track"))
        self.assertEqual((delivery.tracking_url, len(mail.outbox)), ("", 2))
        self.step(delivery, "delivered")
        self.assertIn("Only a parcel on its way", self.step(delivery, "track", link=LINK))

    def test_a_link_that_is_none_sends_nothing(self):
        delivery = self.sold()
        self.assertIn("The tracking link is not one", self.step(delivery, "ship", carrier="DHL", link="http://dhl.de/1"))
        self.assertEqual((delivery.state, delivery.carrier, delivery.news_at, mail.outbox), ("preparing", "", None, []))

    def test_a_button_pressed_twice_is_one_step_and_one_mail(self):
        delivery = self.sold()
        again = Delivery.objects.get(pk=delivery.pk)                                        # the second request read it before the first wrote
        with self.captureOnCommitCallbacks(execute=True):
            services.ship(delivery)
            with self.assertRaises(services.ShopError):
                services.ship(again)
        self.assertEqual(len(mail.outbox), 1)

    def test_a_mail_that_cannot_go_out_does_not_undo_the_step(self):
        delivery = self.sold()
        with override_settings(EMAIL_BACKEND="nowhere.Backend"), self.assertLogs("ultrastore_portal.shops.progress", "WARNING"):
            self.step(delivery, "ship")
        self.assertEqual(delivery.state, "shipped")

    def test_a_refund_that_is_refused_is_not_mailed_as_one(self):
        delivery = self.sold()
        self.step(delivery, "delivered")
        mail.outbox.clear()
        from unittest import mock
        with mock.patch.object(billing, "refund", side_effect=billing.BillingError(502, "provider", "The provider said no")):
            self.assertIn("the refund did not go through", self.step(delivery, "returned"))
        self.assertEqual(mail.outbox, [])

    def test_what_waits_for_the_seller_stands_first(self):
        there, back, sent, refunded, waits = (self.sold() for _ in range(5))
        for delivery in (there, back):
            self.step(delivery, "delivered")
        services.request_return(back, "Too bright.")
        self.step(sent, "ship")
        billing.refund(refunded.order, None)
        rows = [d.pk for d in self.client.get("/console/deliveries/").context["rows"]]
        self.assertEqual(rows, [back.pk, waits.pk, sent.pk, refunded.pk, there.pk])
        self.assertContains(self.client.get("/console/deliveries/"), "Refunded: do not send it")

    def test_only_the_seller_moves_a_parcel(self):
        delivery = self.sold()
        self.sign_in("bolt@example.org")
        for action in ("ship", "track", "delivered"):
            self.assertEqual(self.client.post(f"/console/deliveries/{delivery.pk}/{action}/").status_code, 404)

    def test_the_buyers_page_leads_to_the_carrier(self):
        delivery = self.sold()
        path = f"/orders/{delivery.order.public_id}/?secret={delivery.order.secret}"
        self.assertContains(self.client.get(path), "You get a mail when it is sent")
        self.step(delivery, "ship", link=LINK)
        page = self.client.get(path)
        self.assertContains(page, "Follow the parcel")
        self.assertContains(page, f'href="{LINK.replace("&", "&amp;")}" target="_blank" rel="noopener noreferrer nofollow"')
        self.assertContains(page, "it leads to dhl.de.")

    def test_the_receipt_of_goods_says_what_comes_next(self):
        delivery = self.sold()
        billing.send_receipt(delivery.order)
        self.assertIn("You get a mail when it is on its way.", mail.outbox[0].body)
        self.assertNotIn("licence", mail.outbox[0].body)


class ApiTests(ParcelCase):
    def ask(self, method: str = "get", user=None, scope: str = "openid purchases", body: dict | None = None, status: int = 200) -> dict:
        headers = {}
        if user is not None:
            grant = Grant.objects.create(user=user, client=Client.objects.get(client_id="ultraaccount"), scope=scope, auth_time=timezone.now())
            headers = {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}
        response = self.client.get("/v1/parcels", headers=headers) if method == "get" else \
            self.client.post("/v1/parcels/seen", body or {}, content_type="application/json", headers=headers)
        self.assertEqual(response.status_code, status, response.content[:300])
        return response.json()

    def test_the_app_reads_every_step_and_says_what_was_shown(self):
        delivery = self.sold(buyer=self.kim)
        first = self.ask(user=self.kim)
        self.assertEqual((first["unread"], [(p["state"], p["unread"]) for p in first["parcels"]]), (0, [("preparing", False)]))
        self.step(delivery, "ship", carrier="DHL", tracking="JD1", link=LINK)
        self.assertIn("The UltraStore app shows the same under your account.", mail.outbox[0].body)
        read = self.ask(user=self.kim)
        parcel, today = read["parcels"][0], timezone.localdate().isoformat()
        self.assertEqual(read["unread"], 1)
        self.assertEqual({k: parcel[k] for k in ("name", "quantity", "seller", "state", "carrier", "tracking", "tracking_url", "paid_on", "shipped_on", "delivered_on", "unread")},
                         {"name": "Lamp & Shade", "quantity": 1, "seller": self.acme.name, "state": "shipped", "carrier": "DHL", "tracking": "JD1",
                          "tracking_url": LINK, "paid_on": today, "shipped_on": today, "delivered_on": "", "unread": True})
        self.assertIn(f"/orders/{delivery.order.public_id}/?secret=", parcel["url"])
        # Delivered between the reading and the showing: that is news still.
        self.step(delivery, "delivered")
        self.assertEqual(self.ask("post", self.kim, body={"as_of": read["as_of"]})["unread"], 1)
        again = self.ask(user=self.kim)
        self.assertEqual((again["unread"], again["parcels"][0]["state"]), (1, "delivered"))
        self.assertEqual(self.ask("post", self.kim, body={"as_of": again["as_of"]})["unread"], 0)
        self.assertEqual(self.ask(user=self.kim)["parcels"][0]["unread"], False)

    def test_what_was_bought_signed_out_with_the_accounts_address_is_there(self):
        self.sold(email="Kim@Example.net")
        self.sold(email="somebody@example.net")
        lee = User.objects.create_user("lee@example.net", PASSWORD, name="Lee", email_verified=True)
        self.sold(buyer=lee, email="kim@example.net")                                       # another account's, whatever address it gave
        self.assertEqual(len(self.ask(user=self.kim)["parcels"]), 1)
        self.assertEqual(len(self.ask(user=lee)["parcels"]), 1)

    def test_one_account_does_not_mark_anothers(self):
        delivery = self.sold(buyer=self.kim)
        self.step(delivery, "ship")
        lee = User.objects.create_user("lee@example.net", PASSWORD, name="Lee", email_verified=True)
        self.ask("post", lee, body={"as_of": timezone.now().isoformat()})
        self.assertEqual(self.ask(user=self.kim)["unread"], 1)

    def test_a_day_to_come_marks_nothing_that_has_not_happened(self):
        delivery = self.sold(buyer=self.kim)
        self.step(delivery, "ship")
        self.ask("post", self.kim, body={"as_of": (timezone.now() + dt.timedelta(days=900)).isoformat()})
        self.step(delivery, "delivered")
        self.assertEqual(self.ask(user=self.kim)["unread"], 1)

    def test_a_refund_before_it_was_sent_is_a_cancelled_parcel(self):
        delivery = self.sold(buyer=self.kim)
        billing.refund(delivery.order, None)
        self.assertEqual(self.ask(user=self.kim)["parcels"][0]["state"], "cancelled")

    def test_who_may_ask(self):
        self.assertEqual(self.ask(status=401)["error"], "sign_in_required")
        self.assertEqual(self.ask(user=self.kim, scope="openid affiliate", status=403)["error"], "insufficient_scope")
        for body in ({}, {"as_of": "yesterday"}, {"as_of": "2026-13-45T00:00:00Z"}, {"as_of": "2026-12-01T00:00:00"}):
            self.assertEqual(self.ask("post", self.kim, body=body, status=400)["error"], "bad_request", body)

    def test_the_applications_client_may_ask_for_the_scope_unless_the_installation_chose_its_own(self):
        client = Client.objects.filter(client_id="ultraaccount")
        self.assertIn("purchases", client.get().allowed_scopes())
        client.get().full_clean()
        module = MigrationExecutor(connection).loader.get_migration("identity", "0005_purchases_scope")
        allow = next(op for op in module.operations if hasattr(op, "code")).code
        from django.apps import apps
        client.update(scopes="openid email")
        allow(apps, None)
        self.assertEqual(client.get().scopes, "openid email")

    def test_goods_sold_before_have_a_delivery_to_mark(self):
        delivery = self.sold()
        Delivery.objects.all().delete()
        module = MigrationExecutor(connection).loader.get_migration("shops", "0005_parcel_progress")
        fill = next(op for op in module.operations if hasattr(op, "code")).code
        from django.apps import apps
        fill(apps, None)
        fill(apps, None)
        made = Delivery.objects.get()
        self.assertEqual((made.order_id, made.state, made.address), (delivery.order_id, "preparing", ""))
        self.assertEqual(Payment.objects.get(order=made.order).waits_for, "sending")
