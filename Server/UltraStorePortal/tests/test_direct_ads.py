"""Direct ads and the two invitations, through the portal's pages: somebody
without a shop sends an advertisement of their own, the operator looks at
it, and only then it appears - by itself, on the front pages and in the
lists of the shops it was sent for; and every shop's pages invite to
publish there and, where a place is open, to advertise."""

from __future__ import annotations

import datetime as dt
from decimal import Decimal

from django.core import mail
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.promote import decide, direct, services
from ultrastore_portal.promote.models import Balance, Campaign, Click, DirectAd, Placement, PolicyVersion
from ultrastore_portal.store import services as store
from ultrastore_portal.store.models import AuditEntry, Publisher, Report
from ultrastore_portal.web.take_part import PUBLISH

from .test_portal import PASSWORD, ROOT, User, picture
from .test_promote import PromoteCase

FRONT = {"store": "/", "games": "/games/", "market": "/market/", "trade": "/trade/", "video": "/video/", "music": "/music/", "books": "/books/"}


class DirectCase(PromoteCase):
    def setUp(self):
        super().setUp()
        self.person = User.objects.create_user("print@example.org", PASSWORD, name="Pat", email_verified=True)

    def fields(self, **changed) -> dict:
        data = {"headline": "Posters printed in two days", "text": "Send a PDF, get it on paper.", "link": "https://harbourprint.example/posters",
                "image": picture(1200, 440, name="ad.png"), "shops": ["store"], "daily_budget": "5.00", "starts": timezone.localdate().isoformat(), "ends": "",
                "advertiser": "Harbour Print", "website": "https://www.harbourprint.example", "email": "print@example.org"}
        data.update(changed)
        return {key: value for key, value in data.items() if value is not None}

    def send(self, **changed) -> DirectAd:
        """One sent through the form, by the person without a shop."""
        self.sign_in("print@example.org")
        before = set(DirectAd.objects.values_list("pk", flat=True))
        response = self.post("/promote/advertise/", self.fields(**changed))
        self.assertEqual(response.status_code, 302, response.context and response.context["form"].errors)
        return DirectAd.objects.exclude(pk__in=before).get()

    def decide_on(self, ad, action="confirm", message="", version=None):
        self.sign_in("operator@example.org")
        ad = DirectAd.objects.get(pk=ad.pk)
        return self.post(f"/operator/promote/ads/{ad.campaign_id}/", {"action": action, "message": message, "version": ad.version if version is None else version}, follow=True)

    def change(self, ad, **changed):
        self.sign_in("print@example.org")
        return self.post(f"/promote/campaigns/{ad.campaign_id}/ad/", self.fields(**{"image": None, **changed}))

    def running(self, **changed) -> DirectAd:
        ad = self.send(**changed)
        self.fund(ad.campaign.publisher)
        self.decide_on(ad)
        self.client.logout()
        return DirectAd.objects.get(pk=ad.pk)

    def titles(self, placement="store-home", **context) -> list[str]:
        return [ad.campaign.title for ad in decide.decide(placement, **context)]

    def open_shops(self):
        """Every shop's places, as the operator opens them."""
        self.sign_in("operator@example.org")
        for area in ("market", "trade", "video", "music", "books"):
            self.client.post("/operator/promote/", {"action": "open_area", "area": area})
        self.client.logout()


class AdvertiserTests(DirectCase):
    def test_somebody_without_a_shop_sends_an_ad_and_it_appears_once_it_is_confirmed(self):
        # The form asks for an account, and comes back to where it was opened from.
        response = self.client.get("/promote/advertise/?shop=store&list=graphics")
        self.assertIn("next=/promote/advertise/%3Fshop%3Dstore", response["Location"])
        self.sign_in("print@example.org")
        page = self.client.get("/promote/advertise/?shop=store&list=graphics")
        self.assertEqual([row["area"] for row in page.context["rows"] if row["ticked"]], ["store"])
        self.assertEqual([item["key"] for row in page.context["rows"] for item in row["rows"] if item["ticked"]], ["store:graphics"])
        self.assertContains(page, "Who advertises")
        ad = self.send()
        advertiser = ad.campaign.publisher
        self.assertEqual((advertiser.name, advertiser.advertiser_only, advertiser.approved, advertiser.may_advertise), ("Harbour Print", True, False, True))
        self.assertEqual((ad.state, ad.campaign.app, ad.shops), (DirectAd.WAITING, None, ["store"]))
        self.assertEqual(ad.picture.width, 1200)
        # It waits, funded or not: nowhere shown, nothing charged, and its page says so.
        self.fund(advertiser)
        self.assertEqual(self.titles(), [])
        self.assertNotContains(self.client.get("/"), "Posters printed in two days")
        self.assertContains(self.client.get(f"/promote/campaigns/{ad.campaign_id}/"), "It waits for the store.")
        # The operator sees it, with what the portal could tell about it.
        self.sign_in("operator@example.org")
        self.assertContains(self.client.get("/operator/"), "1 ad waits")
        page = self.client.get("/operator/promote/ads/")
        for words in ("Posters printed in two days", "Advertiser, no shop", "https://harbourprint.example/posters", "The one the advertiser gave", "1200 x 440, the right shape", "Confirm, and let it run"):
            self.assertContains(page, words)
        mail.outbox.clear()
        response = self.decide_on(ad)
        self.assertContains(response, "It appears by itself.")
        self.assertContains(response, "Nothing waits")
        self.assertEqual(([m.to for m in mail.outbox], "your ad is confirmed" in mail.outbox[0].subject), ([["print@example.org"]], True))
        self.assertIn("in: App store.", mail.outbox[0].body)
        # And there it is, marked, with who paid one click away; a click is charged and leaves the store.
        self.client.logout()
        page = self.client.get("/")
        for words in ("Posters printed in two days", "Send a PDF, get it on paper.", "harbourprint.example", "Direct ad", "Sponsored", 'rel="nofollow sponsored noopener"'):
            self.assertContains(page, words)
        token = page.context["ads"][0].token
        why = self.client.get(f"/promote/why/{token}/")
        self.assertContains(why, "Harbour Print")
        self.assertContains(why, "It is a direct ad")
        out = self.client.get(f"/promote/go/{token}/")
        self.assertEqual((out.status_code, out["Location"]), (302, "https://harbourprint.example/posters"))
        self.assertEqual(self.balance(advertiser), Decimal("19.95"))
        self.assertEqual(Click.objects.filter(valid=True).count(), 1)
        self.assertNotIn("promote", " ".join(self.client.session.keys()))   # nothing kept of who clicked: no order here follows
        actions = AuditEntry.objects.filter(target=str(ad.campaign_id), target_kind="campaign").values_list("action", flat=True)
        self.assertEqual(set(actions), {"promote.direct.add", "promote.direct.confirm"})

    def test_what_the_form_refuses(self):
        self.sign_in("print@example.org")
        for changed, words in (({"headline": "Posters from 9.90 EUR"}, "No price and no rating"), ({"headline": "Rated 4.8/5 by all"}, "No price and no rating"),
                               ({"headline": "Now 20 % off"}, "No price and no rating"), ({"link": "http://harbourprint.example/"}, "starts with https"),
                               ({"link": "https://192.168.1.4/"}, "names a website, not a number"), ({"link": "https://localhost/"}, "Where it leads"),
                               ({"link": "https://harbourprint.example@evil.example/"}, "hides where it leads"), ({"link": "https://harbourprint.example:8443/"}, "names no port"),
                               ({"image": picture(600, 220)}, "1200 x 440 at the least"), ({"image": picture(1400, 1400)}, "another shape"), ({"image": None}, "This field is required"),
                               ({"shops": []}, ""), ({"shops": ["market"]}, ""), ({"daily_budget": "0.10"}, "greater than or equal to 1.00"),
                               ({"daily_budget": "900.00"}, "first 30 days"), ({"starts": "2020-01-01"}, "still to come"), ({"advertiser": ""}, "This field is required"),
                               ({"ends": (timezone.localdate() - dt.timedelta(days=1)).isoformat()}, "Not before")):
            with self.subTest(changed):
                response = self.post("/promote/advertise/", self.fields(**changed))
                self.assertEqual(response.status_code, 200)
                self.assertContains(response, words)
                self.assertTrue(response.context["form"].errors)
        # Nothing was left behind by any of them - no advertiser either.
        self.assertEqual((DirectAd.objects.count(), Publisher.objects.filter(advertiser_only=True).count()), (0, 0))
        for headline in ("100 % cotton shirts", "Open 24/7 in Berlin", "3 stories of a house", "Learn 5 languages"):
            self.assertEqual(direct.price_in(headline), "", headline)

    def test_a_publisher_sends_one_too_and_only_who_may(self):
        self.sign_in("dev@example.org")
        self.assertNotContains(self.client.get("/promote/advertise/"), "Who advertises")
        self.assertContains(self.client.get("/promote/"), "New direct ad")
        self.assertEqual(self.post("/promote/advertise/", self.fields()).status_code, 302)
        ad = DirectAd.objects.get()
        self.assertEqual(ad.campaign.publisher, self.acme)
        # A member who only reads the numbers starts nothing; somebody else's is not there.
        member = User.objects.create_user("reads@example.org", PASSWORD, email_verified=True)
        self.acme.members.create(user=member, role="finance")
        self.sign_in("reads@example.org")
        self.assertRedirects(self.client.get("/promote/advertise/"), "/promote/")
        self.sign_in("other@example.org")
        self.assertEqual(self.client.get(f"/promote/campaigns/{ad.campaign_id}/ad/").status_code, 404)
        # Suspended, a publisher advertises nothing, and what ran does not.
        self.fund(self.acme)
        self.decide_on(ad)
        self.assertEqual(self.titles(), ["Posters printed in two days"])
        with self.captureOnCommitCallbacks(execute=True):
            store.decide_publisher(self.acme, self.operator, "suspend", "Look into it.")
        self.assertEqual(self.titles(), [])
        self.sign_in("dev@example.org")
        self.assertRedirects(self.client.get("/promote/advertise/"), "/console/")

    def test_the_policy_in_force_is_accepted_with_it(self):
        PolicyVersion.objects.create(version=1, text="Be honest.", in_force_from=timezone.localdate())
        self.sign_in("print@example.org")
        self.assertContains(self.post("/promote/advertise/", self.fields()), "Accept the advertising policy")
        self.assertEqual(Publisher.objects.filter(advertiser_only=True).count(), 0)
        ad = self.running(accept_policy="on")
        self.assertEqual(self.titles(), ["Posters printed in two days"])
        self.assertIsNone(services.policy_due(ad.campaign.publisher))

    def test_switched_off_there_is_no_form(self):
        with override_settings(PROMOTE=False):
            for path in ("/promote/advertise/", "/promote/places/"):
                self.assertEqual(self.client.get(path).status_code, 404)
        page = self.client.get("/promote/places/")
        self.assertContains(page, "Place a direct ad")
        rows = {row["name"]: row for row in page.context["rows"]}
        self.assertEqual((rows["App store"]["home"].floor, rows["Marketplace"]["open"]), (Decimal("0.05"), False))
        self.assertContains(page, "Not open for advertisements yet")


class ConfirmTests(DirectCase):
    def test_a_change_waits_again_and_its_old_link_opens_nothing(self):
        ad = self.running()
        token = decide.decide("store-home")[0].token
        # The budget and the days change without another look.
        self.assertEqual(self.change(ad, daily_budget="7.00").status_code, 302)
        ad.refresh_from_db()
        self.assertEqual((ad.state, Campaign.objects.get(pk=ad.campaign_id).daily_budget), (DirectAd.CONFIRMED, Decimal("7.00")))
        self.assertEqual(self.titles(), ["Posters printed in two days"])
        for changed in ({"headline": "Something else now"}, {"text": "Another line."}, {"link": "https://elsewhere.example/"}, {"image": picture(1200, 441, name="other.png")}):
            with self.subTest(changed):
                self.change(ad, **changed)
                ad.refresh_from_db()
                self.assertEqual((ad.state, self.titles()), (DirectAd.WAITING, []))
                # A link on a page somebody has open does not lead to what nobody looked at, and is not charged.
                before = self.balance(ad.campaign.publisher)
                self.assertRedirects(self.client.get(f"/promote/go/{token}/"), "/", fetch_redirect_response=False)
                self.assertEqual(self.balance(ad.campaign.publisher), before)
                self.change(ad)
                self.decide_on(ad)
                ad.refresh_from_db()
                self.assertEqual(ad.state, DirectAd.CONFIRMED)

    def test_one_more_shop_waits_and_one_less_does_not(self):
        self.open_shops()
        ad = self.running(shops=["store", "music"])
        self.change(ad, shops=["store"])
        ad.refresh_from_db()
        self.assertEqual((ad.state, ad.shops), (DirectAd.CONFIRMED, ["store"]))
        self.change(ad, shops=["store", "music"])       # it was confirmed for both
        ad.refresh_from_db()
        self.assertEqual((ad.state, ad.shops), (DirectAd.CONFIRMED, ["store", "music"]))
        self.change(ad, shops=["store", "books"])
        ad.refresh_from_db()
        self.assertEqual((ad.state, self.titles()), (DirectAd.WAITING, []))

    def test_the_operator_decides_on_what_was_on_the_page(self):
        ad = self.send()
        seen = ad.version
        self.change(ad, headline="Something else now")
        self.assertContains(self.decide_on(ad, version=seen), "The advertiser changed it since you opened this page")
        ad.refresh_from_db()
        self.assertEqual(ad.state, DirectAd.WAITING)
        # A change is asked for with a reason, read by the advertiser, who sends it again.
        self.assertContains(self.decide_on(ad, "change"), "Say what to change")
        mail.outbox.clear()
        self.assertContains(self.decide_on(ad, "change", "Say what you print."), "and sends it again")
        self.assertIn("Say what you print.", mail.outbox[0].body)
        self.assertContains(self.decide_on(ad), "This one is decided")   # not confirmed over the change that was asked
        self.sign_in("print@example.org")
        self.assertContains(self.client.get(f"/promote/campaigns/{ad.campaign_id}/"), "Say what you print.")
        self.assertContains(self.client.get("/promote/"), "change asked")
        self.change(ad, headline="Posters, printed")
        ad.refresh_from_db()
        self.assertEqual((ad.state, ad.message), (DirectAd.WAITING, ""))
        # Refused, it is over: no change brings it back, and it never cost anything.
        self.fund(ad.campaign.publisher)
        self.decide_on(ad, "refuse", "We do not advertise this.")
        ad.refresh_from_db()
        self.assertEqual((ad.state, ad.campaign.state, self.titles()), (DirectAd.REFUSED, Campaign.ENDED, []))
        self.assertRedirects(self.change(ad, headline="Once more"), f"/promote/campaigns/{ad.campaign_id}/")
        self.assertContains(self.client.get(f"/promote/campaigns/{ad.campaign_id}/"), "We do not advertise this.")
        self.assertEqual(self.balance(ad.campaign.publisher), Decimal("20.00"))

    def test_who_may_confirm(self):
        ad = self.send()
        self.assertEqual(self.client.get("/operator/promote/ads/").status_code, 403)
        self.assertEqual(self.client.post(f"/operator/promote/ads/{ad.campaign_id}/", {"action": "confirm", "version": ad.version}).status_code, 403)
        ad.refresh_from_db()
        self.assertEqual(ad.state, DirectAd.WAITING)

    def test_a_first_ad_and_a_foreign_website_are_pointed_at(self):
        ad = self.send(link="https://elsewhere.example/", website="https://harbourprint.example")
        found = {what: (state, words) for state, what, words in direct.checks(ad)}
        self.assertEqual((found["Whose website"][0], found["Earlier ads"][0]), (direct.LOOK, direct.LOOK))
        self.assertIn("Not the one the advertiser gave", found["Whose website"][1])
        self.decide_on(ad)
        again = {what: state for state, what, _ in direct.checks(self.send(link="https://shop.harbourprint.example/"))}
        self.assertEqual((again["Whose website"], again["Earlier ads"]), (direct.OK, direct.OK))
        self.assertEqual(ad.campaign.publisher, DirectAd.objects.last().campaign.publisher)   # the same advertiser, not another one

    def test_one_may_lead_to_a_page_in_a_shop(self):
        ad = self.running(link=f"{ROOT}/market/")
        self.assertEqual({what: state for state, what, _ in direct.checks(ad)}["Whose website"], direct.OK)
        page = self.client.get("/")
        self.assertContains(self.client.get(f"/promote/why/{page.context['ads'][0].token}/"), "a page in one of our shops")


class PlaceTests(DirectCase):
    def test_on_front_pages_and_in_lists_and_nowhere_else(self):
        self.open_shops()
        ad = self.running(shops=["store", "music", "books"], lists=["store:graphics"])
        name = [ad.headline]
        self.assertEqual(self.titles("store-home"), name)
        self.assertEqual(self.titles("music-home"), name)
        self.assertEqual(self.titles("market-home"), [])                          # a shop it was not sent for
        self.assertEqual(self.titles("store-category", category="graphics"), name)
        self.assertEqual(self.titles("store-category", category="office"), [])    # only the list it chose
        self.assertEqual(self.titles("music-genre", category="jazz"), name)       # none chosen: all of that shop's
        self.assertEqual(self.titles("store-search", q="posters printed"), [])
        self.assertEqual(self.titles("music-search", q="posters printed"), [])
        self.assertEqual(self.titles("books-browse", q="posters"), [])            # one placement for both: a search is still none
        self.assertEqual(self.titles("store-detail", listing="org.zeta.darkroom"), [])
        self.assertNotContains(self.client.get("/apps/?q=photo"), ad.headline)
        self.assertContains(self.client.get("/category/graphics/"), ad.headline)
        self.assertNotContains(self.client.get("/category/office/"), ad.headline)
        # Beside a listing's own advertisement, and one of an advertiser's on a page.
        self.fund(self.acme)
        self.campaign(self.editor)
        self.assertEqual(set(self.titles("store-home")), {ad.headline, "Photo Editor"})
        self.running(headline="Flags for every balcony")
        self.assertEqual(len([t for t in self.titles("store-home") if t != "Photo Editor"]), 1)

    def test_its_days_its_balance_and_the_stores_stop(self):
        later = timezone.localdate() + dt.timedelta(days=3)
        ad = self.running(starts=later.isoformat())
        self.assertEqual(self.titles(), [])
        self.assertIn(later.isoformat(), Campaign.objects.get(pk=ad.campaign_id).standing()[1])
        Campaign.objects.filter(pk=ad.campaign_id).update(starts=timezone.localdate())
        self.assertEqual(self.titles(), [ad.headline])
        token = decide.decide("store-home")[0].token
        self.sign_in("operator@example.org")
        self.client.post("/operator/promote/", {"action": "stop", "campaign": ad.campaign_id, "reason": "The page changed."})
        self.assertEqual(self.titles(), [])
        self.assertRedirects(self.client.get(f"/promote/go/{token}/"), "/", fetch_redirect_response=False)
        self.client.post("/operator/promote/", {"action": "release", "campaign": ad.campaign_id})
        self.assertEqual(self.titles(), [ad.headline])
        Balance.objects.filter(publisher=ad.campaign.publisher).update(amount=0)
        self.assertEqual(self.titles(), [])

    def test_the_library_names_what_was_confirmed(self):
        ad = self.running()
        self.client.get("/")
        page = self.client.get("/promote/library/?q=posters")
        self.assertContains(page, "Posters printed in two days")
        self.assertContains(page, "leads to harbourprint.example")
        self.change(ad, headline="Nobody read this yet")
        self.client.logout()
        page = self.client.get("/promote/library/")
        self.assertContains(page, "A direct ad")
        self.assertNotContains(page, "Nobody read this yet")
        self.assertNotContains(self.client.get("/promote/library/?q=nobody"), "Harbour Print")
        rows = self.client.get("/v1/promote/library").json()
        self.assertNotIn("Nobody read this yet", str(rows))

    def test_somebody_reports_one(self):
        self.running()
        token = self.client.get("/").context["ads"][0].token
        self.assertContains(self.client.get(f"/promote/report/{token}/"), "harbourprint.example")
        self.assertEqual(self.post(f"/promote/report/{token}/", {"kind": "misleading", "text": "It is not what it says."}).status_code, 302)
        self.assertIn("harbourprint.example in store-home", Report.objects.get(target_kind="ad").target)

    def test_a_client_gets_one_only_when_it_draws_them(self):
        self.running()
        ask = lambda **more: self.client.post("/v1/promote/decide", {"placement": "store-home", "context": {}, **more}, content_type="application/json").json()["ads"]
        self.assertEqual(ask(), [])
        found, = ask(direct=True)
        self.assertEqual((found["kind"], found["id"], found["name"]), ("direct", "harbourprint.example", "Posters printed in two days"))
        card = found["card"]
        self.assertEqual((card["headline"], card["domain"], card["picture"]["width"], card["picture"]["height"]), ("Posters printed in two days", "harbourprint.example", 1200, 440))
        self.assertTrue(card["picture"]["url"].startswith(ROOT + "/"))
        self.assertEqual(card["open_url"], f"{ROOT}/promote/go/{found['token']}/")


class AdvertiserAccountTests(DirectCase):
    def test_an_advertiser_has_none_of_a_publishers_pages(self):
        ad = self.send()
        advertiser = ad.campaign.publisher
        self.assertRedirects(self.client.get("/console/"), "/promote/")
        self.assertNotContains(self.client.get("/promote/"), "Create an app")
        for path in ("/console/apps/new/", "/console/products/new/", "/console/publisher/"):
            self.assertNotEqual(self.client.get(path).status_code, 200, path)
        self.client.logout()
        self.assertEqual(self.client.get(f"/publisher/{self.acme.slug}/").status_code, 200)
        self.assertEqual(self.client.get(f"/publisher/{advertiser.slug}/").status_code, 404)
        self.assertNotIn(advertiser.slug, str(self.catalog()))

    def test_it_applies_to_publish_with_the_account_it_has(self):
        ad = self.running()
        advertiser = ad.campaign.publisher
        self.sign_in("print@example.org")
        self.assertContains(self.client.get("/console/apply/"), "Harbour Print")
        form = {"slug": advertiser.slug, "name": "Harbour Print", "website": "", "support_email": "print@example.org", "description": "", "accept_terms": "on"}
        self.assertEqual(self.post("/console/apply/", form).status_code, 302)
        advertiser.refresh_from_db()
        self.assertEqual((advertiser.state, advertiser.advertiser_only), (Publisher.APPLIED, True))
        self.assertEqual(self.titles(), [ad.headline])                            # the ad goes on meanwhile
        with self.captureOnCommitCallbacks(execute=True):
            store.decide_publisher(advertiser, self.operator, "reject", "Tell us more.")
        advertiser.refresh_from_db()
        self.assertEqual((advertiser.state, advertiser.advertiser_only, advertiser.may_advertise), (Publisher.APPROVED, True, True))
        self.assertContains(self.client.get("/console/apply/"), "Tell us more.")
        self.post("/console/apply/", form)
        advertiser.refresh_from_db()
        with self.captureOnCommitCallbacks(execute=True):
            store.decide_publisher(advertiser, self.operator, "approve")
        advertiser.refresh_from_db()
        self.assertEqual((advertiser.approved, advertiser.advertiser_only), (True, False))
        self.assertEqual(self.client.get("/console/apps/new/").status_code, 200)
        self.assertEqual(self.titles(), [ad.headline])

    def test_the_account_leaves_once_its_ads_are_over(self):
        ad = self.running()
        self.assertIn("ads that have not ended", closure.refusal(self.person))
        self.sign_in("print@example.org")
        self.client.post(f"/promote/campaigns/{ad.campaign_id}/end/")
        self.assertEqual(closure.refusal(self.person), "")
        closure.erase(self.person)
        gone = Publisher.objects.get(pk=ad.campaign.publisher_id)
        self.assertEqual((gone.name, gone.website, gone.support_email, gone.members.count()), ("Advertiser (account closed)", "", "", 0))
        self.assertNotIn("harbour", gone.slug)
        owner = self.acme.members.first().user
        self.assertIn("owns a publisher", closure.refusal(owner))                 # a publisher's owner, as before


class InvitationTests(DirectCase):
    def test_every_shop_invites_to_publish_in_its_own_words(self):
        for advertising in (True, False):
            with override_settings(PROMOTE=advertising):
                for shop, path in FRONT.items():
                    with self.subTest(shop=shop, advertising=advertising):
                        page = self.client.get(path)
                        self.assertContains(page, PUBLISH[shop]["title"])
                        self.assertContains(page, PUBLISH[shop]["button"])
                        self.assertContains(page, f"take-{shop}")
                        self.assertEqual("Only want to advertise?" in page.content.decode(), advertising)
        # Two offers, each with its own button and its own way in.
        page = self.client.get("/market/")
        self.assertContains(page, 'href="/console/products/new/?kind=goods"')
        self.assertContains(page, 'href="/promote/advertise/?shop=market"')

    def test_the_form_behind_it_is_the_shops_own(self):
        self.sign_in("dev@example.org")
        self.assertEqual(self.client.get("/console/apps/new/?category=games").context["form"].initial, {"category": "games"})
        self.assertContains(self.client.get("/console/products/new/?kind=ebook"), '<option value="ebook" selected>')
        self.assertEqual(self.client.get("/console/apps/new/?category=nonsense").status_code, 200)
        self.assertEqual(self.client.get("/console/products/new/?kind=nonsense").status_code, 200)
        self.client.logout()
        self.assertIn("next=/console/products/new/%3Fkind%3Debook", self.client.get("/console/products/new/?kind=ebook")["Location"])

    def test_a_list_ends_with_it_and_a_search_does_not(self):
        card, strip = "part part-publish take-store h-100", "Be seen in"
        self.assertContains(self.client.get("/category/graphics/"), card)
        self.assertContains(self.client.get("/category/graphics/"), "Be seen in Graphics")
        self.assertContains(self.client.get("/category/graphics/"), "from 0.08 EUR a click")
        self.assertContains(self.client.get("/category/graphics/"), "/promote/advertise/?shop=store&amp;list=graphics")
        for path in ("/apps/?q=photo", "/apps/?q=nothing-like-it"):
            self.assertNotContains(self.client.get(path), card)
            self.assertNotContains(self.client.get(path), strip)
        self.assertContains(self.client.get("/category/games/"), "take-games")       # the games' own words in the app store's list of games
        self.assertContains(self.client.get("/market/g/garden/"), "part part-publish take-market h-100")   # an empty list invites too

    def test_a_long_list_does_not_invite(self):
        from unittest import mock
        with mock.patch("ultrastore_portal.web.storefront.PAGE_SIZE", 1):          # three apps: three pages
            self.assertNotContains(self.client.get("/apps/?page=3"), "part-publish")
        with mock.patch("ultrastore_portal.web.storefront.PAGE_SIZE", 2):          # two: at the end of the last
            self.assertNotContains(self.client.get("/apps/"), "part-publish")
            self.assertContains(self.client.get("/apps/?page=2"), "part-publish")

    def test_an_open_place_is_offered_and_a_taken_or_closed_one_is_not(self):
        self.assertContains(self.client.get("/"), "Your ad here")
        self.assertContains(self.client.get("/"), "Pay from 0.05 EUR a click")
        self.assertNotContains(self.client.get("/market/g/garden/"), "Be seen in")  # the marketplace's places are not open yet
        Placement.objects.filter(key="store-home").update(slots=1)
        self.running()
        page = self.client.get("/")
        self.assertContains(page, "Posters printed in two days")
        self.assertNotContains(page, "Your ad here")
        Placement.objects.filter(key="store-home").update(state=Placement.CLOSED)
        page = self.client.get("/")
        self.assertNotContains(page, "Your ad here")
        self.assertContains(page, "Only want to advertise?")                       # the way in stays
        with override_settings(PROMOTE=False):
            self.assertNotContains(self.client.get("/category/graphics/"), "Be seen in")


class GamesTests(DirectCase):
    def test_a_games_advertisement_is_in_the_games_shop(self):
        game = self.make_app(self.acme, "org.acme.race", name="Race", category="games", game_genre="racing")
        self.make_release(game)
        self.fund(self.acme)
        self.campaign(game, places=("games-home", "games-genre", "store-home"))
        self.assertEqual(self.titles("games-home"), ["Race"])
        self.assertEqual(self.titles("games-genre", category="racing"), ["Race"])
        self.assertEqual(self.titles("games-genre", category="puzzle"), [])
        self.assertContains(self.client.get("/games/"), "Sponsored")
        with self.assertRaises(services.Refused):
            self.campaign(self.editor, places=("games-home",))                     # an app that is no game
        ad = self.running(shops=["games"], lists=["games:racing"])
        self.assertIn(ad.headline, self.titles("games-genre", category="racing"))
        self.assertNotIn(ad.headline, self.titles("games-genre", category="puzzle"))
        self.assertContains(self.client.get("/games/racing/"), "Be seen in Racing")
