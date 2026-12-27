"""What a seller is told of the goods they sold (shops/selling.py): a mail
for each basket, and the reminder of parcels that are not marked sent."""

from __future__ import annotations

import datetime as dt
import io
from decimal import Decimal as D

from django.core import mail
from django.core.management import call_command
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts.models import User
from ultrastore_portal.billing import services as billing
from ultrastore_portal.billing.models import Order, Payout
from ultrastore_portal.shops import selling, services
from ultrastore_portal.shops.models import Checkout, Delivery
from ultrastore_portal.store.models import PublisherMember

from .test_portal import PASSWORD
from .test_shops import ShopCase, blob


class SellerCase(ShopCase):
    def setUp(self):
        super().setUp()
        self.lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Lamp & Shade", "40.00", genre="home", stock=90)
        self.chair = self.make_product(self.acme, "goods", "org.acme.chair", "Chair", "90.00", genre="home", stock=90, delivery_days=10)
        self.acme.support_email = "shop@acme.example"
        self.acme.save()
        owner = self.acme.members.get().user
        self.people = sorted([owner.email, "shop@acme.example"])
        mail.outbox.clear()

    def paid(self, *apps: str, days_ago: int = 0) -> list[Delivery]:
        """A basket with one of each, paid."""
        checkout = Checkout.objects.create(total=D("0"), currency="EUR", payer_email="kim@example.net", name="Kim", street="Way 1", postcode="10115", city="Berlin", country="DE")
        orders = [billing.create_order(app, email="kim@example.net", checkout=checkout) for app in apps]
        checkout.total = sum(order.amount for order in orders)
        checkout.save()
        self.post(f"/pay/{checkout.public_id}/test/", {"outcome": "paid"})
        self.when(orders, days_ago)
        return [Delivery.objects.get(order=order) for order in orders]

    def when(self, orders, days_ago: int) -> None:
        Order.objects.filter(pk__in=[order.pk for order in orders]).update(paid_at=timezone.now() - dt.timedelta(days=days_ago))

    def to_the_seller(self) -> list:
        return [m for m in mail.outbox if "kim@example.net" not in m.to]


class SoldTests(SellerCase):
    def test_a_sale_is_mailed_to_those_who_can_send_it(self):
        dev = User.objects.create_user("packer@acme.example", PASSWORD, name="Packer")
        count = User.objects.create_user("analyst@acme.example", PASSWORD, name="Analyst")
        PublisherMember.objects.create(publisher=self.acme, user=dev, role=PublisherMember.DEVELOPER)
        PublisherMember.objects.create(publisher=self.acme, user=count, role=PublisherMember.ANALYST)
        delivery, = self.paid("org.acme.lamp")
        told, = self.to_the_seller()
        self.assertEqual((told.to, told.subject), (sorted([*self.people, "packer@acme.example"]), "UltraStore: you sold 1 x Lamp & Shade"))
        for part in ("1 x Lamp & Shade - 40.00 EUR", delivery.order.public_id, "You promise 3 working days\nto the door.", "/console/deliveries/",
                     "What is not marked as sent is not paid out."):
            self.assertIn(part, told.body)
        for private in ("Way 1", "Berlin", "kim@example.net", "secret"):                  # it stands on the page, which knows when nothing is to be sent any more
            self.assertNotIn(private, told.body)

    def test_a_basket_is_one_mail_for_each_seller(self):
        self.make_product(self.bolt, "goods", "org.bolt.box", "Tool box", "30.00", genre="home", stock=5)
        mail.outbox.clear()
        self.paid("org.acme.lamp", "org.bolt.box", "org.acme.chair")
        told = {m.subject: m for m in self.to_the_seller()}
        self.assertEqual(sorted(told), ["UltraStore: you sold 1 x Tool box", "UltraStore: you sold 2 articles in one order"])
        acme = told["UltraStore: you sold 2 articles in one order"].body
        self.assertTrue("Lamp & Shade" in acme and "Chair" in acme and "Tool box" not in acme and "promise 3 working" in acme)

    def test_a_payment_reported_twice_is_one_mail(self):
        delivery, = self.paid("org.acme.lamp")
        self.post(f"/pay/{delivery.order.checkout.public_id}/test/", {"outcome": "paid"})
        self.assertEqual(len(self.to_the_seller()), 1)

    def test_goods_bought_without_the_basket_have_no_address(self):
        order = billing.create_order("org.acme.lamp", email="kim@example.net")
        self.post(f"/pay/{order.public_id}/test/?secret={order.secret}", {"outcome": "paid"})
        self.assertIn("Nobody was asked for an address", self.to_the_seller()[0].body)

    def test_what_nobody_has_to_send_is_no_mail(self):
        self.make_product(self.acme, "ebook", "org.acme.book", "A book", "5.00", genre="fiction", file=blob("book.epub"))
        mail.outbox.clear()
        order = billing.create_order("org.acme.book", email="kim@example.net")
        self.post(f"/pay/{order.public_id}/test/?secret={order.secret}", {"outcome": "paid"})
        order.refresh_from_db()
        self.assertTrue(order.is_paid)
        self.assertEqual(self.to_the_seller(), [])

    def test_who_bought_goods_may_buy_more(self):
        kim = User.objects.create_user("kim@example.net", PASSWORD, name="Kim")
        delivery, = self.paid("org.acme.lamp")
        Order.objects.filter(pk=delivery.order_id).update(buyer=kim)
        self.sign_in("kim@example.net")
        page = self.client.get("/market/p/org.acme.lamp/")
        self.assertContains(page, "Add to basket")
        self.assertNotContains(page, "You own this")

    def test_a_mail_that_cannot_go_out_does_not_undo_the_sale(self):
        with override_settings(EMAIL_BACKEND="nowhere.Backend"), self.assertLogs("ultrastore_portal", "WARNING"):
            delivery, = self.paid("org.acme.lamp")
        self.assertTrue(delivery.order.is_paid)


class ReminderTests(SellerCase):
    def remind(self, in_days: int = 0) -> list:
        mail.outbox.clear()
        selling.remind(timezone.localdate() + dt.timedelta(days=in_days))
        return [(m.to, m.subject.removeprefix("UltraStore: ")) for m in mail.outbox]

    def test_a_parcel_not_sent_after_some_days(self):
        delivery, = self.paid("org.acme.lamp", days_ago=2)
        self.assertEqual(self.remind(), [])
        self.assertEqual(self.remind(1), [(self.people, "a parcel waits to be sent")])
        text = mail.outbox[0].body
        for part in ("one parcel is not marked as sent. Its buyer has paid and waits:", "1 x Lamp & Shade - paid on", "3 days ago", delivery.order.public_id, "/console/deliveries/"):
            self.assertIn(part, text)
        self.assertNotIn("Way 1", text)
        delivery.refresh_from_db()
        self.assertIsNotNone(delivery.reminded_at)

    def test_again_after_a_week_until_it_is_sent(self):
        delivery, = self.paid("org.acme.lamp", days_ago=3)
        self.assertEqual([len(self.remind(day)) for day in (0, 1, 6, 7)], [1, 0, 0, 1])
        services.ship(delivery)
        self.assertEqual(self.remind(30), [])

    def test_one_mail_names_every_parcel_and_a_new_one_starts_it(self):
        self.paid("org.acme.lamp", days_ago=5)
        self.assertEqual(len(self.remind()), 1)
        self.paid("org.acme.lamp", days_ago=2)
        self.assertEqual(self.remind(1), [(self.people, "2 parcels wait to be sent")])
        self.assertEqual((mail.outbox[0].body.count("1 x Lamp & Shade"), self.remind(2)), (2, []))

    def test_a_product_that_promises_longer_is_not_late(self):
        self.paid("org.acme.chair", days_ago=9)
        self.assertEqual([len(self.remind(day)) for day in (0, 1)], [0, 1])

    def test_each_seller_hears_of_their_own(self):
        self.make_product(self.bolt, "goods", "org.bolt.box", "Tool box", "30.00", genre="home", stock=5)
        self.paid("org.acme.lamp", "org.bolt.box", days_ago=4)
        self.assertEqual(len(self.remind()), 2)
        for told in mail.outbox:
            self.assertEqual("Lamp" in told.body, "Tool box" not in told.body)

    def test_nothing_of_what_is_not_to_be_sent(self):
        refunded, settled, closed = (self.paid("org.acme.lamp", days_ago=30)[0] for _ in range(3))
        billing.refund(refunded.order, None)
        sale = settled.order.payments.get()                                                  # from before "sent" was asked for
        sale.payout = Payout.objects.create(publisher=self.acme, amount=D("28.00"), currency="EUR", until=timezone.localdate())
        sale.save()
        self.assertEqual(self.remind(), [(self.people, "a parcel waits to be sent")])
        self.assertIn(closed.order.public_id, mail.outbox[0].body)
        self.acme.state = self.acme.SUSPENDED                                                # cannot open the page
        self.acme.save()
        self.assertEqual(self.remind(30), [])

    def test_a_mail_that_did_not_go_out_is_tried_again(self):
        self.paid("org.acme.lamp", days_ago=4)
        with override_settings(EMAIL_BACKEND="nowhere.Backend"), self.assertLogs("ultrastore_portal.shops.selling", "WARNING"):
            self.assertEqual(self.remind(), [])
        self.assertEqual(len(self.remind(1)), 1)

    def test_the_daily_run_reminds_and_the_store_can_switch_it_off(self):
        self.paid("org.acme.lamp", days_ago=4)
        with override_settings(SHIP_REMINDER_DAYS=0):
            self.assertEqual(self.remind(), [])
        out = io.StringIO()
        call_command("maintain", stdout=out)
        self.assertIn("shops remind: 1 seller(s) reminded of parcels to send", out.getvalue())
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/deliveries/"), "a reminder when a parcel is not marked sent after 3 days")
