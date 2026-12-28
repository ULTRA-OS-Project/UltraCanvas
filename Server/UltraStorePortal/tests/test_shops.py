"""The shops beside the app store (shops/): a merchant lists goods, an
offer, a video, an album, a book; the pages show them; a buyer fills a
basket from two sellers and pays once; the goods are delivered, reviewed
and returned; a quote is asked and answered; the files of a bought title
are the buyer's."""

from __future__ import annotations

from decimal import Decimal as D

from django.core import mail
from django.core.files.uploadedfile import SimpleUploadedFile
from django.test import override_settings

from ultrastore_portal.billing.models import Order, Payment
from ultrastore_portal.shops import services
from ultrastore_portal.shops.models import Checkout, Delivery, Product, QuoteRequest, Review, Track
from ultrastore_portal.store.models import App

from .test_portal import PortalCase, picture


def blob(name: str = "file.bin", text: str = "bytes") -> SimpleUploadedFile:
    return SimpleUploadedFile(name, text.encode(), content_type="application/octet-stream")


class ShopCase(PortalCase):
    provider = dict(PAYMENT_PROVIDER="test", RESTRICTED_SECRET="link-secret")

    def setUp(self):
        super().setUp()
        override = override_settings(**self.provider)
        override.enable()
        self.addCleanup(override.disable)
        self.acme = self.make_publisher()
        self.bolt = self.make_publisher("bolt@example.org", "bolt")

    def make_product(self, publisher, kind: str, app_id: str, name: str, price: str = "", publish: bool = True, **facts) -> Product:
        app = App(app_id=app_id, publisher=publisher, kind=kind, name=name, summary=f"{name} in one line", description="All about it.",
                  pricing_model="one-time" if price else "free", price=D(price) if price else None, currency="EUR", featured=facts.pop("featured", False))
        app.icon.save("cover.png", picture(400, 400), save=False)
        app.save()
        from ultrastore_portal.shops.constants import SHOP_OF
        product = Product(app=app, shop=SHOP_OF[kind], **facts)
        product.save()
        if publish:
            self.go_live(product)
        return product

    def go_live(self, product: Product) -> None:
        """Sent by its merchant and released by the operator."""
        self.assertEqual(services.publish(product, None), [])
        released = services.decide(product, self.operator, services.RELEASE, version=product.version)
        product.published_at, product.submitted_at, product.confirmed_at = released.published_at, None, released.confirmed_at

    def pay_basket(self) -> Checkout:
        checkout = Checkout.objects.order_by("-id").first()
        self.assertEqual(self.post(f"/pay/{checkout.public_id}/test/", {"outcome": "paid"}).status_code, 302)
        return checkout


class MarketTests(ShopCase):
    def test_a_basket_from_two_sellers_is_paid_once_delivered_reviewed_and_returned(self):
        lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", creator="Nordlicht", stock=8, delivery_price="4.90",
                                 free_delivery_from="50.00", regular_price="59.00")
        cable = self.make_product(self.acme, "goods", "org.acme.cable", "Cable", "12.00", genre="electronics", stock=100, delivery_price="4.90", free_delivery_from="50.00")
        chair = self.make_product(self.bolt, "goods", "org.bolt.chair", "Chair", "99.00", genre="home", stock=2, delivery_price="0")
        home = self.client.get("/market/")
        self.assertContains(home, "Today's deals")
        self.assertContains(home, "-32%")                       # 40 of 59
        self.assertContains(home, 'href="/market/g/home/"')
        self.assertContains(self.client.get("/market/g/home/?delivery=free"), "Chair")
        self.assertNotContains(self.client.get("/market/g/home/?delivery=free"), "Aura lamp")
        page = self.client.get("/market/p/org.acme.lamp/")
        self.assertContains(page, "In stock")
        self.assertContains(page, "Delivery 4.90 EUR, free from 50.00, 3 working days")
        # Two of the lamp, a cable: Acme's goods pass 50.00, delivery is free; the chair pays none anyway.
        self.client.post("/basket/add/", {"product": "org.acme.lamp", "quantity": 2})
        self.client.post("/basket/add/", {"product": "org.acme.cable", "quantity": 1})
        self.client.post("/basket/add/", {"product": "org.bolt.chair", "quantity": 1})
        basket = self.client.get("/basket/")
        self.assertContains(basket, "4 items from 2 sellers")
        self.assertContains(basket, "<b>191.00 EUR</b>")
        self.assertContains(self.client.get("/"), "Basket <span")
        # Without an address goods are refused; with one the checkout opens the orders.
        refused = self.client.post("/basket/checkout/", {"email": "buyer@example.org"})
        self.assertContains(refused, "This field is required")
        done = self.client.post("/basket/checkout/", {"email": "buyer@example.org", "name": "Kim Buyer", "street": "Main 1", "postcode": "10115", "city": "Berlin", "country": "DE"})
        checkout = Checkout.objects.get()
        self.assertRedirects(done, f"/pay/{checkout.public_id}/", fetch_redirect_response=False)
        self.assertEqual((checkout.total, checkout.orders.count()), (D("191.00"), 3))
        self.assertContains(self.client.get(f"/pay/{checkout.public_id}/"), "Pay 191.00 EUR")
        self.pay_basket()
        orders = {o.app.app_id: o for o in Order.objects.all()}
        self.assertTrue(all(o.is_paid for o in orders.values()))
        self.assertEqual((orders["org.acme.lamp"].amount, orders["org.acme.lamp"].quantity, orders["org.acme.lamp"].delivery_charge), (D("80.00"), 2, D("0")))
        self.assertEqual(Payment.objects.filter(kind="sale").count(), 3)
        lamp.refresh_from_db(), chair.refresh_from_db()
        self.assertEqual((lamp.stock, lamp.sold, chair.stock), (6, 2, 1))
        self.assertEqual(Delivery.objects.count(), 3)
        self.assertEqual(Delivery.objects.get(order=orders["org.bolt.chair"]).address, "Kim Buyer, Main 1, 10115 Berlin, DE")
        self.assertEqual(len([m for m in mail.outbox if "your purchase" in m.subject]), 3)
        summary = self.client.get(f"/basket/done/{checkout.public_id}/")
        self.assertContains(summary, "Thank you for your order")
        self.assertContains(summary, "Delivery to Kim Buyer")
        # The buyer's order page: the delivery, no review before it is delivered.
        lamp_order = orders["org.acme.lamp"]
        order_page = self.client.get(f"/orders/{lamp_order.public_id}/?secret={lamp_order.secret}")
        self.assertContains(order_page, "Preparing")
        self.assertContains(order_page, "once it is delivered")
        self.assertNotContains(order_page, "Install it")
        # Acme ships and delivers from the console.
        self.sign_in("dev@example.org")
        deliveries = self.client.get("/console/deliveries/")
        self.assertContains(deliveries, "Kim Buyer")
        delivery = Delivery.objects.get(order=lamp_order)
        self.post(f"/console/deliveries/{delivery.pk}/ship/", {"carrier": "DHL", "tracking": "JD1"})
        self.post(f"/console/deliveries/{delivery.pk}/delivered/")
        delivery.refresh_from_db()
        self.assertEqual((delivery.state, delivery.carrier), ("delivered", "DHL"))
        self.client.logout()
        # The buyer reviews it; the stars come from a delivered order and nowhere else.
        self.assertFalse(services.may_review(orders["org.acme.cable"]))
        self.client.post(f"/orders/{lamp_order.public_id}/review/?secret={lamp_order.secret}", {"rating": 4, "title": "Warm light", "text": "Good.", "name": "Kim"})
        lamp.refresh_from_db()
        self.assertEqual((lamp.rating_avg, lamp.rating_count), (D("4.0"), 1))
        page = self.client.get("/market/p/org.acme.lamp/")
        self.assertContains(page, "Warm light")
        self.assertContains(page, "4.0 (1)")
        self.assertEqual(self.client.get("/v1/products/org.acme.lamp").json()["rating"], {"average": "4.0", "count": 1})
        self.assertContains(self.client.get("/market/browse/?rating=4"), "Aura lamp")
        self.assertNotContains(self.client.get("/market/browse/?rating=4"), "Chair")
        # Acme replies; the buyer asks for a return; Acme has the goods back and the order alone is refunded.
        self.sign_in("dev@example.org")
        self.post(f"/console/reviews/{Review.objects.get().pk}/reply/", {"reply": "Thank you, Kim."})
        self.client.logout()
        self.assertContains(self.client.get("/market/p/org.acme.lamp/"), "Thank you, Kim.")
        self.client.post(f"/orders/{lamp_order.public_id}/return/?secret={lamp_order.secret}", {"reason": "Too big."})
        delivery.refresh_from_db()
        self.assertEqual(delivery.return_reason, "Too big.")
        self.sign_in("dev@example.org")
        self.post(f"/console/deliveries/{delivery.pk}/returned/")
        lamp_order.refresh_from_db()
        self.assertEqual((lamp_order.status, lamp_order.refunded), (Order.REFUNDED, D("80.00")))
        self.assertEqual(Payment.objects.filter(kind="refund").get().amount, D("80.00"))
        self.assertEqual(Order.objects.get(app=cable.app).status, Order.PAID)

    def test_what_is_not_live_is_not_shown_and_the_catalog_stays_software(self):
        lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", stock=1)
        draft = self.make_product(self.acme, "goods", "org.acme.draft", "Draft", "1.00", genre="home", stock=1, publish=False)
        self.assertContains(self.client.get("/market/"), "Aura lamp")
        self.assertNotContains(self.client.get("/market/"), "Draft")
        self.assertEqual(self.client.get("/market/p/org.acme.draft/").status_code, 404)
        self.assertEqual(self.client.get("/v1/products/org.acme.draft").status_code, 404)
        self.assertEqual(self.client.get("/v1/catalog.json").json()["apps"], [])      # the native store's catalog: software only
        self.assertNotContains(self.client.get("/apps/"), "Aura lamp")
        self.assertEqual(self.client.get("/apps/org.acme.lamp/").status_code, 404)
        self.assertEqual(self.client.get("/v1/apps?q=lamp").json()["count"], 0)
        lamp.app.suspended = True
        lamp.app.save()
        self.assertEqual(self.client.get("/market/p/org.acme.lamp/").status_code, 404)
        self.assertEqual(self.client.get("/v1/products?shop=market").json()["count"], 0)
        self.assertEqual(self.client.get("/v1/products?shop=nope").status_code, 400)
        self.assertEqual(services.problems_of(draft), [])
        no_stock = self.make_product(self.acme, "goods", "org.acme.none", "None", "1.00", genre="home", stock=0, publish=False)
        self.assertEqual(services.problems_of(no_stock), ["stock above zero"])

    def test_the_merchant_lists_goods_through_the_console(self):
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/products/"), "Sell beyond apps")
        self.assertRedirects(self.post("/console/products/new/", {"kind": "goods", "name": "Aura lamp", "app_id": "org.acme.lamp"}), "/console/products/org.acme.lamp/")
        page = self.client.get("/console/products/org.acme.lamp/")
        self.assertContains(page, "Goods facts")
        self.assertContains(page, "Department")
        self.assertNotContains(page, "Minimum order")
        saved = self.client.post("/console/products/org.acme.lamp/", {
            "l-name": "Aura lamp", "l-summary": "Warm light", "l-description": "A lamp.", "l-tags": "", "l-age_rating": "", "l-pricing_model": "one-time",
            "l-price": "40.00", "l-currency": "EUR", "l-icon": picture(400, 400), "f-genre": "home", "f-creator": "Nordlicht", "f-regular_price": "", "f-deal_until": "",
            "f-stock": "5", "f-condition": "new", "f-sku": "AL-2", "f-delivery_days": "3", "f-delivery_price": "4.90", "f-free_delivery_from": "", "f-returns_days": "30"})
        self.assertRedirects(saved, "/console/products/org.acme.lamp/")
        product = Product.objects.get()
        self.assertEqual((product.genre, product.stock, product.app.price, product.returns_days), ("home", 5, D("40.00"), 30))
        self.post("/console/products/org.acme.lamp/pictures/", {"image": picture(300, 300)})
        self.assertEqual(product.images.count(), 1)
        self.post("/console/products/org.acme.lamp/publish/")
        product.refresh_from_db()
        self.assertEqual((product.published_at, product.waiting), (None, True))   # the operator looks at a new one first (test_waiting.py)
        self.assertContains(self.client.get("/console/products/"), "Waits for the store")
        services.decide(product, self.operator, services.RELEASE, version=product.version)
        self.assertContains(self.client.get("/console/products/"), "Published")
        self.assertContains(self.client.get("/market/p/org.acme.lamp/"), "AL-2")
        self.post("/console/products/org.acme.lamp/unpublish/")
        self.assertEqual(self.client.get("/market/p/org.acme.lamp/").status_code, 404)
        # Another publisher's product is not this console's.
        self.make_product(self.bolt, "goods", "org.bolt.chair", "Chair", "99.00", genre="home", stock=2)
        self.assertEqual(self.client.get("/console/products/org.bolt.chair/").status_code, 404)
        # The app console does not list products, and an app cannot be created as one.
        self.assertNotContains(self.client.get("/console/"), 'href="/console/apps/org.acme.lamp/"')
        self.assertContains(self.client.post("/console/apps/new/", {"name": "X", "app_id": "org.acme.x", "kind": "goods", "category": ""}), "Select a valid choice")


class TradeTests(ShopCase):
    def test_tiers_quotes_and_an_order_at_a_tier(self):
        bolts = self.make_product(self.bolt, "offer", "org.bolt.m8", "M8 bolts", "0.50", genre="materials", creator="Bolt Works", unit="piece", min_order=100,
                                  lead_time_days=10, price_tiers="1000:0.40, 5000:0.30", samples=True, origin_country="DE")
        self.assertEqual(bolts.tiers, [(1000, D("0.40")), (5000, D("0.30"))])
        self.assertEqual((bolts.price_for(100), bolts.price_for(1000), bolts.price_for(9000)), (D("0.50"), D("0.40"), D("0.30")))
        page = self.client.get("/trade/p/org.bolt.m8/")
        self.assertContains(page, "1000 and more")
        self.assertContains(page, "Minimum order 100 pieces")
        self.assertContains(page, "Request a quote")
        self.assertContains(self.client.get("/trade/"), "Samples available")
        sent = self.client.post("/trade/p/org.bolt.m8/", {"name": "Lee", "company": "Lee GmbH", "email": "lee@example.org", "quantity": 20000, "message": "Zinc plated?"})
        self.assertRedirects(sent, "/trade/p/org.bolt.m8/")
        quote = QuoteRequest.objects.get()
        self.assertEqual((quote.quantity, quote.company), (20000, "Lee GmbH"))
        self.sign_in("bolt@example.org")
        self.assertContains(self.client.get("/console/quotes/"), "Zinc plated?")
        self.post(f"/console/quotes/{quote.pk}/", {"answer": "0.25 at 20000, zinc plated, 3 weeks."})
        quote.refresh_from_db()
        self.assertIsNotNone(quote.answered_at)
        self.assertIn("0.25 at 20000", mail.outbox[-1].body)
        self.assertEqual(mail.outbox[-1].to, ["lee@example.org"])
        self.client.logout()
        # Below the minimum the basket lifts the quantity; at 1000 the tier price applies.
        self.client.post("/basket/add/", {"product": "org.bolt.m8", "quantity": 10})
        self.assertContains(self.client.get("/basket/"), 'value="100"')
        line = services.basket_of(self.client.get("/basket/").wsgi_request).lines.get()
        services.set_quantity(line, 1000)
        self.assertEqual(line.total, D("400.00"))
        self.client.post("/basket/checkout/", {"email": "lee@example.org", "country": "DE"})
        checkout = self.pay_basket()
        order = checkout.orders.get()
        self.assertEqual((order.quantity, order.list_price, order.amount, order.is_paid), (1000, D("0.40"), D("400.00"), True))
        self.assertEqual(self.client.get("/v1/products/org.bolt.m8").json()["offer"]["tiers"], [{"from": 1000, "price": "0.40"}, {"from": 5000, "price": "0.30"}])


class VideoTests(ShopCase):
    def test_free_plays_paid_sells_and_the_channel_page(self):
        free = self.make_product(self.acme, "video", "org.acme.intro", "Intro to ULTRA OS", genre="tech", creator="ULTRA OS Project", duration_seconds=45,
                                 file=blob("intro.mp4"), chapters="00:00 Hello\n00:20 The desktop", licence="cc-by")
        paid = self.make_product(self.acme, "video", "org.acme.course", "The course", "9.00", genre="education", creator="ULTRA OS Project", duration_seconds=3600,
                                 file=blob("course.mp4"), sample=blob("trailer.mp4"))
        home = self.client.get("/video/")
        self.assertContains(home, "Shorts")
        self.assertContains(home, "Intro to ULTRA OS")
        watch = self.client.get("/video/p/org.acme.intro/")
        self.assertContains(watch, "<video")
        self.assertContains(watch, "CC BY")
        self.assertContains(watch, "The desktop")
        self.assertEqual(self.client.get("/video/p/org.acme.intro/play/").status_code, 302)
        free.refresh_from_db()
        self.assertEqual(free.views, 1)
        locked = self.client.get("/video/p/org.acme.course/")
        self.assertContains(locked, "The trailer. The video itself plays once it is bought.")
        self.assertContains(locked, "Buy 9.00 EUR")
        self.assertEqual(self.client.get("/video/p/org.acme.course/play/").status_code, 404)
        self.client.post("/basket/add/", {"product": "org.acme.course"})
        self.client.post("/basket/checkout/", {"email": "viewer@example.org", "country": "DE"})
        checkout = self.pay_basket()
        self.assertContains(self.client.get("/video/p/org.acme.course/"), "You own this")
        self.assertEqual(self.client.get("/video/p/org.acme.course/play/").status_code, 302)
        order = checkout.orders.get()
        order_page = self.client.get(f"/orders/{order.public_id}/?secret={order.secret}")
        self.assertContains(order_page, "Download video")
        self.assertContains(order_page, "Publish the review")
        self.assertEqual(self.client.get(f"/orders/{order.public_id}/file/?secret={order.secret}").status_code, 302)
        channel = self.client.get("/video/s/acme/")
        self.assertContains(channel, "Channel")
        self.assertContains(channel, "2 listings")
        self.assertContains(self.client.get("/video/s/acme/?kind=shorts"), "Intro to ULTRA OS")
        self.assertNotContains(self.client.get("/video/s/acme/?kind=shorts"), "The course")
        self.assertEqual(self.client.get("/v1/products?shop=video&kind=shorts").json()["count"], 1)
        paid.refresh_from_db()
        self.assertEqual(paid.sold, 1)


class MusicTests(ShopCase):
    def test_an_album_with_tracks_its_sample_and_the_bought_downloads(self):
        album = self.make_product(self.acme, "album", "org.acme.lowtide", "Low Tide", "8.00", genre="jazz", creator="Kesselhaus Quartet", sample=blob("sample.mp3"), publish=False)
        self.assertEqual(services.problems_of(album), ["at least one track or episode"])
        Track.objects.create(product=album, position=1, title="Harbour", duration_seconds=200, file=blob("1.flac"))
        Track.objects.create(product=album, position=2, title="Tide", duration_seconds=260, file=blob("2.flac"))
        self.go_live(album)
        show = self.make_product(self.acme, "podcast", "org.acme.show", "The Show", genre="talk", creator="Acme", publish=False)
        Track.objects.create(product=show, position=1, title="Episode 1", duration_seconds=1800, file=blob("e1.mp3"))
        self.go_live(show)
        home = self.client.get("/music/")
        self.assertContains(home, "Charts")
        self.assertContains(home, "Podcasts")
        page = self.client.get("/music/p/org.acme.lowtide/")
        self.assertContains(page, "2 tracks")
        self.assertContains(page, "Buy to play")
        self.assertContains(page, 'src="/media/')                       # the sample plays before anyone pays
        self.assertEqual(self.client.get(f"/music/p/org.acme.lowtide/play/{album.tracks.first().pk}/").status_code, 404)
        episodes = self.client.get("/music/p/org.acme.show/")
        self.assertContains(episodes, "1 episode")
        self.assertEqual(self.client.get(f"/music/p/org.acme.show/play/{show.tracks.first().pk}/").status_code, 302)   # free: it plays
        self.client.post("/basket/add/", {"product": "org.acme.lowtide"})
        self.client.post("/basket/checkout/", {"email": "fan@example.org", "country": "DE"})
        checkout = self.pay_basket()
        order = checkout.orders.get()
        order_page = self.client.get(f"/orders/{order.public_id}/?secret={order.secret}")
        self.assertContains(order_page, "Harbour")
        self.assertEqual(order_page.content.decode().count("Download</a>"), 2)
        self.assertEqual(self.client.get(f"/orders/{order.public_id}/file/{album.tracks.last().pk}/?secret={order.secret}").status_code, 302)
        self.assertContains(self.client.get("/music/p/org.acme.lowtide/"), "<audio")
        self.assertContains(self.client.get("/music/s/acme/"), "Artist")
        card = self.client.get("/v1/products?shop=music&kind=album").json()["results"][0]
        self.assertEqual([t["title"] for t in card["media"]["tracks"]], ["Harbour", "Tide"])
        self.assertEqual(card["media"]["duration_seconds"], 0)   # the console's track upload sums it; made directly it is what was set

    def test_tracks_added_in_the_console_sum_the_length(self):
        album = self.make_product(self.acme, "album", "org.acme.lowtide", "Low Tide", "8.00", genre="jazz", creator="Kesselhaus Quartet", publish=False)
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/products/org.acme.lowtide/"), "Tracks")
        self.post("/console/products/org.acme.lowtide/tracks/", {"t-position": 1, "t-title": "Harbour", "t-duration_seconds": 200, "t-file": blob("1.flac")})
        self.post("/console/products/org.acme.lowtide/tracks/", {"t-position": 2, "t-title": "Tide", "t-duration_seconds": 260})
        album.refresh_from_db()
        self.assertEqual((album.tracks.count(), album.duration_seconds, album.duration_label), (2, 460, "7:40"))
        self.post(f"/console/products/org.acme.lowtide/tracks/{album.tracks.last().pk}/delete/")
        album.refresh_from_db()
        self.assertEqual(album.duration_seconds, 200)


class BooksTests(ShopCase):
    def test_two_editions_the_sample_and_the_bought_file(self):
        ebook = self.make_product(self.acme, "ebook", "org.acme.salt", "The Salt Garden", "6.00", genre="fiction", creator="A. Author", pages=320, isbn="978-3-16-148410-0",
                                  file=blob("salt.epub"), sample=blob("sample.epub"), series="The Coast", series_part=1, featured=True)
        audio = self.make_product(self.acme, "audiobook", "org.acme.salt-audio", "The Salt Garden (audiobook)", "12.00", genre="fiction", creator="A. Author",
                                  narrator="N. Reader", duration_seconds=36000, file=blob("salt.m4b"), sample=blob("sample.m4b"), companion=ebook)
        ebook.companion = audio
        ebook.save()
        home = self.client.get("/books/")
        self.assertContains(home, "Book of the month")
        self.assertContains(home, "In both editions")
        self.assertContains(home, "Audiobooks")
        page = self.client.get("/books/p/org.acme.salt/")
        self.assertContains(page, "Also as audiobook: 12.00 EUR")
        self.assertContains(page, "The Coast, part 1")
        self.assertContains(page, "Read the sample")
        self.assertContains(page, "978-3-16-148410-0")
        self.assertEqual(self.client.get("/books/p/org.acme.salt/sample/").status_code, 302)
        ebook.refresh_from_db()
        self.assertEqual(ebook.views, 1)
        self.assertContains(self.client.get("/books/p/org.acme.salt-audio/"), "N. Reader")
        self.assertContains(self.client.get("/books/p/org.acme.salt-audio/"), "10:00:00")
        self.assertContains(self.client.get("/books/browse/?kind=audiobook"), "audiobook)")
        self.assertNotContains(self.client.get("/books/browse/?kind=audiobook"), 'href="/books/p/org.acme.salt/"')
        self.client.post("/basket/add/", {"product": "org.acme.salt"})
        self.client.post("/basket/add/", {"product": "org.acme.salt-audio"})
        self.client.post("/basket/checkout/", {"email": "reader@example.org", "country": "DE"})
        checkout = self.pay_basket()
        self.assertEqual(checkout.total, D("18.00"))
        for order in checkout.orders.all():
            self.assertContains(self.client.get(f"/orders/{order.public_id}/?secret={order.secret}"), "Download")
            self.assertEqual(self.client.get(f"/orders/{order.public_id}/file/?secret={order.secret}").status_code, 302)
        read = Order.objects.get(app=ebook.app)
        self.client.post(f"/orders/{read.public_id}/review/?secret={read.secret}", {"rating": 5, "title": "Lovely", "finished": "on"})
        self.assertContains(self.client.get("/books/p/org.acme.salt/"), "read to the end")
        card = self.client.get("/v1/products/org.acme.salt").json()
        self.assertEqual((card["media"]["companion"], card["media"]["pages"], card["kind"]), ("org.acme.salt-audio", 320, "ebook"))
        # A failed payment leaves the orders unpaid and the files locked.
        self.client.post("/basket/add/", {"product": "org.acme.salt"})
        self.client.post("/basket/checkout/", {"email": "reader@example.org", "country": "DE"})
        second = Checkout.objects.order_by("-id").first()
        self.client.post(f"/pay/{second.public_id}/test/", {"outcome": "failed"})
        self.assertEqual(second.orders.get().status, Order.FAILED)
        self.assertFalse(second.paid)


class AdsTests(ShopCase):
    """UltraAds in the shops: a merchant promotes a product, the card is
    shown in that shop and nowhere else, and an order through the basket
    counts back to the click."""

    def setUp(self):
        super().setUp()
        override = override_settings(PROMOTE=True, PROMOTE_CURRENCY="EUR")
        override.enable()
        self.addCleanup(override.disable)
        from ultrastore_portal.promote.models import Placement
        from ultrastore_portal.store.models import Setting
        Setting.objects.update_or_create(key="promote.pacing", defaults={"value": "0"})
        Placement.objects.filter(area__in=("market", "books")).update(state=Placement.OPEN)
        self.lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", creator="Nordlicht", stock=9)
        self.rival = self.make_product(self.bolt, "goods", "org.bolt.lamp", "Desk lamp", "30.00", genre="home", creator="Bolt", stock=9)
        self.book = self.make_product(self.acme, "ebook", "org.acme.lamps", "Lamps of the North", "6.00", genre="history", creator="A. Author", file=blob("l.epub"))
        self.app = self.make_app(self.acme, "org.acme.lightapp", name="Lamp Designer", category="graphics", tags="lamp")
        self.make_release(self.app)

    def promote(self, listing, places):
        from ultrastore_portal.promote import listing_ads
        from ultrastore_portal.promote import services as ads
        from ultrastore_portal.promote.models import Campaign, LedgerEntry, Placement
        app = getattr(listing, "app", listing)   # a product's listing is its App row
        ads.credit(app.publisher, LedgerEntry.VOUCHER, D("20.00"), "test", self.operator)
        made = Campaign(publisher=app.publisher, app=app, name=app.name, daily_budget=D("5.00"))
        made = ads.save_campaign(made, list(Placement.objects.filter(key__in=places)), None)
        if made.look is not None:   # a product's: the operator confirms it (test_waiting.py)
            listing_ads.decide(made.look, self.operator, listing_ads.CONFIRM, version=made.look.version)
        return made

    def test_a_products_advertisement_stays_in_its_shop(self):
        from ultrastore_portal.promote import services as ads
        from ultrastore_portal.promote.models import Placement
        # A product's Promote page lists its own shop's places and no other; the app store's are refused.
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/products/org.acme.lamp/"), "/console/apps/org.acme.lamp/promote/")
        page = self.client.get("/console/apps/org.acme.lamp/promote/")
        self.assertEqual([g["name"] for g in page.context["groups"]], ["Marketplace"])
        self.assertEqual({row["placement"].key for g in page.context["groups"] for row in g["rows"] if row["ticked"]},
                         {"market-search", "market-department", "market-product", "market-home"})
        refused = self.client.post("/console/apps/org.acme.lamp/promote/", {"places": ["store-search"], "daily_budget": "5.00"})
        self.assertContains(refused, "its advertisements stay there")
        with self.assertRaises(ads.Refused):
            self.promote(self.lamp, ("store-search",))
        self.client.logout()
        self.promote(self.lamp, ("market-search", "market-department", "market-product", "market-home"))
        self.promote(self.book, ("books-browse", "books-home", "books-also"))
        # In the marketplace: the lamp's card in a search it answers but is not listed in, in its department, beside a rival, on the front page.
        self.assertEqual([ad.app.app_id for ad in self.client.get("/market/browse/?q=lamp&price_max=35").context["ads"]], ["org.acme.lamp"])
        self.assertEqual([ad.app.app_id for ad in self.client.get("/market/browse/?q=lamp").context["ads"]], [])        # both lamps in view: no card twice
        self.assertEqual([ad.app.app_id for ad in self.client.get("/market/g/home/?page=1&price_max=35").context["ads"]], ["org.acme.lamp"])
        self.assertEqual([ad.app.app_id for ad in self.client.get("/market/g/electronics/").context["ads"]], [])
        beside = self.client.get("/market/p/org.bolt.lamp/")
        self.assertEqual([ad.app.app_id for ad in beside.context["ads"]], ["org.acme.lamp"])
        self.assertContains(beside, "Sponsored")
        self.assertEqual(len(self.client.get("/market/").context["ads"]), 1)
        # Nowhere else: not in the app store, not in the book shop; the book not in the marketplace.
        self.assertEqual(self.client.get("/apps/?q=lamp").context["ads"], [])
        self.assertEqual(self.client.get("/books/browse/?q=lamp").context["ads"], [])
        self.assertEqual([ad.app.app_id for ad in self.client.get("/books/").context["ads"]], ["org.acme.lamps"])
        self.assertEqual(self.client.get("/books/g/history/").context["ads"], [])   # the one title of the genre is in view already
        self.assertEqual(self.client.get("/market/browse/?q=lamps").context["ads"], [])
        # Asked directly: a marketplace placement never answers with an app, nor the store's with a product.
        self.promote(self.app, ("store-search",))
        from ultrastore_portal.promote import decide
        self.assertEqual([ad.app.app_id for ad in decide.decide("store-search", q="lamp")], ["org.acme.lightapp"])
        self.assertEqual([ad.app.app_id for ad in decide.decide("market-search", q="lamp designer")], [])
        # The operator switches the placement off and the open one stays open elsewhere.
        Placement.objects.filter(key="market-search").update(state=Placement.CLOSED)
        self.assertEqual(self.client.get("/market/browse/?q=lamp&price_max=35").context["ads"], [])

    def test_a_click_a_basket_and_the_order_counted_back(self):
        from ultrastore_portal.promote.models import Attribution, DayCount
        campaign = self.promote(self.lamp, ("market-search",))
        ad = self.client.get("/market/browse/?q=lamp&price_max=35").context["ads"][0]
        self.assertRedirects(self.client.get(f"/promote/go/{ad.token}/"), "/market/p/org.acme.lamp/", fetch_redirect_response=False)
        self.client.post("/basket/add/", {"product": "org.acme.lamp", "quantity": 2})
        self.client.post("/basket/add/", {"product": "org.bolt.lamp", "quantity": 1})
        self.client.post("/basket/checkout/", {"email": "buyer@example.org", "name": "Kim", "street": "Main 1", "postcode": "10115", "city": "Berlin", "country": "DE"})
        self.assertEqual(Attribution.objects.count(), 1)
        self.assertEqual(Attribution.objects.get().order.app, self.lamp.app)   # the rival's line followed no click
        self.pay_basket()
        count = DayCount.objects.get(campaign=campaign, orders__gt=0)
        self.assertEqual((count.orders, count.revenue, count.clicks), (1, D("80.00"), 1))
        self.assertContains(self.client.get(f"/promote/why/{ad.token}/"), "Marketplace")
