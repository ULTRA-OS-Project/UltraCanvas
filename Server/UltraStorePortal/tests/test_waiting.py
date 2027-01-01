"""What waits for the operator: a new product of the shops, a product's
advertisement, and the list the team's application warns from; and the
advertising policy, prepared and put in force."""

from __future__ import annotations

import json
from decimal import Decimal as D

from django.core import mail
from django.test import override_settings

from ultrastore_portal.promote import decide, listing_ads
from ultrastore_portal.promote import services as ads
from ultrastore_portal.promote.models import Campaign, CampaignReview, LedgerEntry, Placement, PolicyVersion
from ultrastore_portal.promote.policy_text import PREPARED
from ultrastore_portal.shops import services
from ultrastore_portal.shops.models import Product
from ultrastore_portal.store import services as store
from ultrastore_portal.store.models import AuditEntry, Publisher, Report, Setting

from .test_portal import PASSWORD, ROOT, User
from .test_shops import ShopCase, blob


class ProductTests(ShopCase):
    def lamp(self, **facts) -> Product:
        return self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", creator="Nordlicht", stock=8, publish=False, **facts)

    def decide_on(self, product, action="release", message="", version=None):
        self.sign_in("operator@example.org")
        product = Product.objects.get(pk=product.pk)
        return self.post(f"/operator/products/{product.app.app_id}/", {"action": action, "message": message, "version": version or product.version}, follow=True)

    def test_a_new_product_is_in_the_shop_once_it_is_released(self):
        lamp = self.lamp()
        self.sign_in("dev@example.org")
        page = self.client.get("/console/products/org.acme.lamp/")
        self.assertContains(page, "Send to the store")
        self.assertContains(page, "A new product is looked at once")
        response = self.post("/console/products/org.acme.lamp/publish/", follow=True)
        self.assertContains(response, "Aura lamp is sent.")
        self.assertContains(response, "It waits for the store.")
        self.assertEqual(self.client.get("/market/p/org.acme.lamp/").status_code, 404)
        lamp.refresh_from_db()
        self.assertEqual((lamp.waiting, lamp.live), (True, False))
        # The operator is told, sees what a buyer would see, and decides on what was on the page.
        self.sign_in("operator@example.org")
        queue = self.client.get("/operator/")
        self.assertContains(queue, "New products waiting for a look")
        self.assertContains(queue, "/operator/products/org.acme.lamp/")
        page = self.client.get("/operator/products/org.acme.lamp/")
        for words in ("What a buyer would see", "Aura lamp in one line", "40.00", "Nordlicht", "8 in stock", "Release it into the shop"):
            self.assertContains(page, words)
        self.assertContains(self.decide_on(lamp, version="another"), "changed it since you opened this page")
        self.assertContains(self.decide_on(lamp, "change"), "Say what to change")
        mail.outbox.clear()
        self.assertContains(self.decide_on(lamp, "change", "The cover shows another lamp."), "the merchant reads your message")
        self.assertIn("The cover shows another lamp.", mail.outbox[0].body)
        self.assertEqual(self.client.get("/market/p/org.acme.lamp/").status_code, 404)
        # The merchant reads it, sends it again, and it is released.
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get("/console/products/org.acme.lamp/"), "The cover shows another lamp.")
        self.assertContains(self.client.get("/console/products/"), "A change is asked for")
        self.post("/console/products/org.acme.lamp/publish/")
        mail.outbox.clear()
        self.assertContains(self.decide_on(lamp), "it is in the marketplace now")
        self.assertIn("is released", mail.outbox[0].subject)
        self.client.logout()
        self.assertContains(self.client.get("/market/p/org.acme.lamp/"), "Aura lamp")
        self.assertEqual(set(AuditEntry.objects.filter(target="org.acme.lamp").values_list("action", flat=True)),
                         {"product.submit", "product.change", "product.release", "product.publish"})
        # From now on it is its merchant's: taken down and published again without another look.
        self.sign_in("dev@example.org")
        self.post("/console/products/org.acme.lamp/unpublish/")
        self.assertNotContains(self.client.get("/console/products/org.acme.lamp/"), "Send to the store")
        self.assertContains(self.post("/console/products/org.acme.lamp/publish/", follow=True), "is in the marketplace")
        self.assertEqual(self.client.get("/market/p/org.acme.lamp/").status_code, 200)

    def test_taken_back_changed_meanwhile_and_suspended(self):
        lamp = self.lamp()
        self.sign_in("dev@example.org")
        self.post("/console/products/org.acme.lamp/publish/")
        seen = Product.objects.get().version
        lamp.app.summary = "Another line"
        lamp.app.save()
        self.assertContains(self.decide_on(lamp, version=seen), "changed it since")
        self.sign_in("dev@example.org")
        self.assertContains(self.post("/console/products/org.acme.lamp/unpublish/", follow=True), "is taken back")
        self.assertEqual(services.waiting().count(), 0)
        self.assertContains(self.decide_on(lamp), "does not wait any more")
        # One that lacks something by now is not released; one that is suspended is off the list.
        services.publish(Product.objects.get(), None)
        Product.objects.update(stock=0)
        self.assertContains(self.decide_on(lamp), "It lacks stock above zero")
        lamp.app.suspended = True
        lamp.app.save()
        self.assertEqual(services.waiting().count(), 0)

    def test_the_switch_and_who_may(self):
        lamp = self.lamp()
        support = User.objects.create_user("sam@example.org", PASSWORD, name="Sam", email_verified=True, is_staff=True, operator_roles=["support"])
        services.publish(lamp, None)
        self.sign_in(support.email)
        self.assertNotContains(self.client.get("/operator/products/org.acme.lamp/"), "Release it into the shop")
        self.post("/operator/products/org.acme.lamp/", {"action": "release", "version": lamp.version})
        self.post("/operator/", {"product_review": "0"})
        self.assertTrue(services.review_on())
        self.assertFalse(Product.objects.get().live)
        self.sign_in("operator@example.org")
        self.assertContains(self.post("/operator/", {"product_review": "0"}, follow=True), "Look at new products first")
        self.assertFalse(services.review_on())
        self.assertEqual(services.publish(Product.objects.get(), None), [])
        self.assertTrue(Product.objects.get().live)
        self.post("/operator/", {"product_review": "1"})
        self.assertEqual(Setting.objects.get(key="shops.review").value, "1")


class ListingAdTests(ShopCase):
    """A product's advertisement waits; an app's does not."""

    def setUp(self):
        super().setUp()
        override = override_settings(PROMOTE=True, PROMOTE_CURRENCY="EUR")
        override.enable()
        self.addCleanup(override.disable)
        Setting.objects.update_or_create(key="promote.pacing", defaults={"value": "0"})
        Placement.objects.filter(area="market", page__in=("home", "category", "search", "detail")).update(state=Placement.OPEN)
        self.lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", creator="Nordlicht", stock=9)
        ads.credit(self.acme, LedgerEntry.VOUCHER, D("20.00"), "test", self.operator)

    def send(self) -> Campaign:
        self.sign_in("dev@example.org")
        response = self.post("/console/apps/org.acme.lamp/promote/", {"places": ["market-home"], "daily_budget": "5.00"}, follow=True)
        self.assertContains(response, "is sent. Somebody at the store looks at it")
        self.assertContains(response, "It waits for the store.")
        return Campaign.objects.get(app=self.lamp.app, state=Campaign.ACTIVE)

    def decide_on(self, campaign, action="confirm", message="", version=None):
        self.sign_in("operator@example.org")
        look = CampaignReview.objects.get(campaign=campaign)
        return self.post(f"/operator/promote/ads/{campaign.pk}/", {"action": action, "message": message, "version": version or look.version}, follow=True)

    def shown(self) -> list[str]:
        return [ad.campaign.title for ad in decide.decide("market-home")]

    def save_listing(self, **changed):
        self.sign_in("dev@example.org")
        data = {"l-name": "Aura lamp", "l-summary": "Aura lamp in one line", "l-description": "All about it.", "l-tags": "", "l-age_rating": "", "l-pricing_model": "one-time",
                "l-price": "40.00", "l-currency": "EUR", "f-genre": "home", "f-creator": "Nordlicht", "f-regular_price": "", "f-deal_until": "", "f-stock": "5", "f-condition": "new",
                "f-sku": "", "f-delivery_days": "3", "f-delivery_price": "4.90", "f-free_delivery_from": "", "f-returns_days": "30", **changed}
        return self.client.post("/console/products/org.acme.lamp/", data, follow=True)

    def test_it_waits_and_what_was_confirmed_is_what_is_shown(self):
        campaign = self.send()
        self.assertEqual(self.shown(), [])
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/"), "1 ad waits")
        page = self.client.get("/operator/promote/ads/")
        for words in ("Aura lamp", "On the front page", "released by the store", "this is the merchant&#x27;s first", "Confirm, and let it run"):
            self.assertContains(page, words)
        self.assertNotContains(page, "Direct ad</span>")
        self.assertContains(self.decide_on(campaign, version="old"), "changed the listing since")
        mail.outbox.clear()
        self.assertContains(self.decide_on(campaign), "It appears by itself.")
        self.assertIn("your ad is confirmed", mail.outbox[0].subject)
        self.assertEqual(self.shown(), ["Aura lamp"])
        # The budget and the price change without another look; the card's words do not.
        self.sign_in("dev@example.org")
        self.post(f"/promote/campaigns/{campaign.pk}/edit/", {"places": ["market-home", "market-search"], "daily_budget": "6.00"})
        self.save_listing(**{"l-price": "35.00"})
        self.assertEqual(self.shown(), ["Aura lamp"])
        self.assertContains(self.save_listing(**{"l-name": "Best lamp there is"}), "waits for the store again")
        self.assertEqual(self.shown(), [])
        self.assertEqual(listing_ads.waiting().count(), 1)
        self.decide_on(campaign)
        self.assertEqual(self.shown(), ["Best lamp there is"])
        # Changed behind the console's back, it is not shown either.
        self.lamp.app.refresh_from_db()
        self.lamp.app.summary = "Something else"
        self.lamp.app.save()
        self.assertEqual(self.shown(), [])
        self.assertEqual(Campaign.objects.get(pk=campaign.pk).standing()[0], "waiting")

    def test_a_change_asked_for_and_a_refusal(self):
        campaign = self.send()
        self.assertContains(self.decide_on(campaign, "change"), "Say what to change")
        self.decide_on(campaign, "change", "The line promises too much.")
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get(f"/promote/campaigns/{campaign.pk}/"), "The line promises too much.")
        self.save_listing(**{"l-price": "35.00"})
        self.assertEqual(listing_ads.waiting().count(), 0)      # nothing of the card changed
        self.save_listing(**{"l-summary": "Warm light"})
        self.assertEqual(listing_ads.waiting().count(), 1)
        self.decide_on(campaign, "refuse", "Not here.")
        campaign.refresh_from_db()
        self.assertEqual((campaign.state, campaign.standing()[0]), (Campaign.ENDED, "refused"))
        self.sign_in("dev@example.org")
        self.assertContains(self.client.get(f"/promote/campaigns/{campaign.pk}/"), "The store did not accept this ad.")
        self.assertEqual(self.send().look.state, CampaignReview.WAITING)      # another one is looked at too

    def test_an_apps_own_ad_needs_no_look(self):
        app = self.make_app(self.acme, "org.acme.lightapp", name="Lamp Designer", category="graphics")
        self.make_release(app)
        self.sign_in("dev@example.org")
        self.assertContains(self.post("/console/apps/org.acme.lightapp/promote/", {"places": ["store-home"], "daily_budget": "5.00"}, follow=True), "is being promoted")
        campaign = Campaign.objects.get(app=app)
        self.assertEqual((campaign.look, listing_ads.waiting().count()), (None, 0))
        self.assertEqual([ad.campaign.title for ad in decide.decide("store-home")], ["Lamp Designer"])
        self.sign_in("operator@example.org")
        self.assertEqual(self.client.get(f"/operator/promote/ads/{campaign.pk}/").status_code, 404)


@override_settings(PROMOTE=True, PROMOTE_CURRENCY="EUR", AFFILIATES=True)
class QueueTests(ShopCase):
    """GET /v1/operators/waiting."""

    def ask(self, email="operator@example.org"):
        token = self.client.post("/v1/operators/signin", json.dumps({"email": email, "password": PASSWORD}), content_type="application/json").json()["token"]
        return self.client.get("/v1/operators/waiting", headers={"Authorization": "Bearer " + token})

    def test_it_names_everything_that_waits_and_where_it_is_decided(self):
        self.assertEqual(self.client.get("/v1/operators/waiting").status_code, 401)
        nothing = self.ask().json()
        self.assertEqual((nothing["count"], [g["kind"] for g in nothing["groups"]]), (0, ["help", "factors", "refunds", "ads", "apps", "products", "publishers", "affiliates", "reports"]))
        self.assertEqual([n["kind"] for n in nothing["notices"]], ["policy"])
        Placement.objects.filter(area="market").exclude(key="market-search").update(state=Placement.OPEN)
        lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", stock=9)
        campaign = ads.save_campaign(Campaign(publisher=self.acme, app=lamp.app, name="Lamp", daily_budget=D("5.00")), [Placement.objects.get(key="market-home")], None)
        book = self.make_product(self.acme, "ebook", "org.acme.salt", "The Salt Garden", "6.00", genre="history", file=blob("s.epub"), publish=False)
        services.publish(book, None)
        app = self.make_app(self.acme, "org.acme.lightapp", name="Lamp Designer", category="graphics")
        store.submit_release(self.make_release(app, publish=False), app.publisher.members.first().user)
        Publisher.objects.create(slug="newcomer", name="Newcomer", support_email="n@example.org")
        Report.objects.create(target="org.acme.lamp", kind="fraud", text="Not what it says.")
        found = self.ask().json()
        groups = {g["kind"]: g for g in found["groups"]}
        self.assertEqual({kind: g["count"] for kind, g in groups.items()}, {"help": 0, "factors": 0, "refunds": 0, "ads": 1, "apps": 1, "products": 1, "publishers": 1, "affiliates": 0, "reports": 1})
        self.assertEqual(found["count"], 5)
        self.assertEqual((groups["ads"]["items"][0]["title"], groups["ads"]["items"][0]["url"]), ("Aura lamp", f"{ROOT}/operator/promote/ads/{campaign.pk}/"))
        self.assertEqual((groups["products"]["items"][0]["title"], groups["products"]["items"][0]["by"]), ("The Salt Garden", "Acme, Books and audiobooks"))
        self.assertIsNotNone(groups["products"]["oldest"])
        self.assertTrue(all(g["yours"] for g in found["groups"]))
        # Every page it names opens.
        self.sign_in("operator@example.org")
        for group in found["groups"]:
            for url in [group["url"], *[item["url"] for item in group["items"]]]:
                self.assertEqual(self.client.get(url.removeprefix(ROOT)).status_code, 200, url)
        # Sent again after a change it is another entry: whoever was told of the first is told again.
        before = groups["products"]["items"][0]["id"]
        services.decide(book, self.operator, services.ASK, "Another cover.", book.version)
        Product.objects.filter(pk=book.pk).update(submitted_at="2030-01-01T00:00:00Z")
        self.assertNotEqual({g["kind"]: g for g in self.ask().json()["groups"]}["products"]["items"][0]["id"], before)

    def test_a_role_reads_all_and_is_told_what_is_its_own(self):
        User.objects.create_user("rita@example.org", PASSWORD, name="Rita", email_verified=True, is_staff=True, operator_roles=["reviewer"])
        self.assertEqual({g["kind"] for g in self.ask("rita@example.org").json()["groups"] if g["yours"]}, {"help", "apps", "products", "publishers"})

    def test_the_policy_prepared_and_put_in_force(self):
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/"), "no advertising policy is in force")
        page = self.client.get("/operator/promote/policy/")
        self.assertContains(page, "No lawyer has read it")
        self.assertEqual(page.context["text"], PREPARED)
        self.assertContains(self.post("/operator/promote/policy/", {"text": "Be nice."}, follow=True), "That is no policy yet")
        self.assertIsNone(PolicyVersion.current())
        self.assertContains(self.post("/operator/promote/policy/", {"text": PREPARED}, follow=True), "Version 1 is in force")
        self.assertNotContains(self.client.get("/operator/"), "no advertising policy is in force")
        self.assertContains(self.client.get("/promote/policy/"), "What is not advertised")
        self.assertEqual(self.ask().json()["notices"], [])
        # A next version says what changed, and is another text.
        self.assertContains(self.post("/operator/promote/policy/", {"text": PREPARED, "changes": "Nothing"}, follow=True), "which is in force")
        self.assertContains(self.post("/operator/promote/policy/", {"text": PREPARED + "\n12. More", "changes": ""}, follow=True), "Say what changed")
        self.post("/operator/promote/policy/", {"text": PREPARED + "\n12. More", "changes": "More."})
        self.assertEqual((PolicyVersion.current().version, AuditEntry.objects.filter(action="promote.policy").count()), (2, 2))
        # From now on nobody sends an ad without accepting it.
        Placement.objects.filter(area="market").exclude(key="market-search").update(state=Placement.OPEN)
        self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", stock=9)
        self.sign_in("dev@example.org")
        page = {"places": ["market-home"], "daily_budget": "5.00"}
        self.assertContains(self.client.post("/console/apps/org.acme.lamp/promote/", page), "Accept the advertising policy to go on.")
        self.assertEqual(self.client.post("/console/apps/org.acme.lamp/promote/", {**page, "accept_policy": "on"}).status_code, 302)
