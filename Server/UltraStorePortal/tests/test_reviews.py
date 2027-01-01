"""Rating and reviewing an app (reviews/, web/reviews.py): who may, what the
page, the structured data and the catalog say, the publisher's reply, the
votes, a report, and a review taken off the page."""

from __future__ import annotations

import datetime as dt
import io
import json
import re

from django.contrib.auth import get_user_model
from django.core import mail
from django.core.management import call_command
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.billing import services as billing
from ultrastore_portal.reviews import services
from ultrastore_portal.reviews.models import AppReview
from ultrastore_portal.store import catalog
from ultrastore_portal.store.models import App, AuditEntry, CatalogSnapshot, Report
from ultrastore_portal.verify import people

from .test_billing import BillingCase
from .test_portal import PASSWORD, ROOT, PortalCase

User = get_user_model()


class ReviewCase(PortalCase):
    def setUp(self):
        super().setUp()
        self.publisher = self.make_publisher()
        self.app = self.make_app(self.publisher)
        self.make_release(self.app, "1.2.0")
        self.page = f"/apps/{self.app.app_id}/"
        self.jonas, self.sofia, self.tomas = (User.objects.create_user(f"{name.split()[0].lower()}@example.net", PASSWORD, name=name, email_verified=True)
                                              for name in ("Jonas Meyer", "Sofia Keller", "Tomas"))

    def write(self, user, rating: int = 5, **said) -> AppReview:
        return services.write(self.app, user, rating=rating, **said)[0]

    def text(self, path: str) -> str:
        response = self.client.get(path)
        self.assertEqual(response.status_code, 200, path)
        return response.content.decode()

    def schema(self, path: str = "") -> dict:
        return json.loads(re.search(r'<script type="application/ld\+json">(.*?)</script>', self.text(path or self.page), re.S).group(1))

    def rated(self) -> tuple[int, str]:
        self.app.refresh_from_db()
        return self.app.rating_count, str(self.app.rating_avg)


class MarkTests(ReviewCase):
    """*Identity checked* beside the name that was checked (verify/people.py)."""
    databases = "__all__"

    def setUp(self):
        super().setUp()   # with a publisher that was approved before UltraVerify was switched on
        override = override_settings(VERIFY=True, VERIFY_KEY="5a" * 32)
        override.enable()
        self.addCleanup(override.disable)

    def test_it_is_beside_the_checked_name_and_no_other(self):
        people.take_over(self.jonas.pk, name="Jonas Meyer", birthday=dt.date(1980, 5, 17), document="passport", country="DE", expires=None, at=timezone.now(), by=None)
        self.write(self.jonas, name="Jonas Meyer")
        self.write(self.sofia, name="Jonas Meyer")   # anybody can sign so
        self.assertNotIn("verify-mark", self.text(self.page))
        mark = people.show_mark(self.jonas)
        for page in (self.page, self.page + "reviews/"):
            self.assertEqual(self.text(page).count("Identity checked"), 1, page)
        self.assertIn(f"/verify/p/{mark.public_id}/", self.text(self.page))
        type(self.jonas).objects.filter(pk=self.jonas.pk).update(is_active=False)
        self.assertNotIn("Identity checked", self.text(self.page))      # closed: no mark, and no page behind it
        type(self.jonas).objects.filter(pk=self.jonas.pk).update(is_active=True)
        self.assertIn("Identity checked", self.text(self.page))
        self.write(self.jonas)   # signed "Jonas M." now
        self.assertNotIn("Identity checked", self.text(self.page))


class WritingTests(ReviewCase):
    def test_a_person_signs_in_rates_and_changes_their_mind(self):
        there = self.page + "review/?rating=4"
        self.assertRedirects(self.client.get(there), "/account/signin/?next=" + there.replace("?", "%3F").replace("=", "%3D"))
        self.sign_in("jonas@example.net")
        form = self.text(there)
        self.assertIn('value="4" checked', form)
        self.assertIn('value="Jonas M."', form)   # how the page offers to sign
        self.assertRedirects(self.post(self.page + "review/", {"rating": "4", "title": "Quiet at last", "text": "Works.", "name": ""}), self.page + "#reviews")
        page = self.text(self.page)
        for said in ("Quiet at last", "Jonas M.", "Your review", "4.0", "1 rating<", "Version 1.2.0"):
            self.assertIn(said, page)
        self.assertNotIn("jonas@", page.replace("jonas@example.net</a>", ""))   # the address is nobody's to read
        self.assertIn('value="4" checked', self.text(self.page + "review/"))
        self.post(self.page + "review/", {"rating": "2", "text": "Not any more.", "name": "JM"})
        self.assertEqual(self.rated(), (1, "2.0"))
        review = AppReview.objects.get()
        self.assertEqual((review.name, review.title, review.initials), ("JM", "", "J"))
        self.assertIsNotNone(review.edited_at)
        self.post(self.page + "review/", {"action": "delete"})
        self.assertEqual((self.rated(), AppReview.objects.count()), ((0, "0.0"), 0))

    def test_a_review_needs_its_stars(self):
        self.sign_in("jonas@example.net")
        for rating in ("", "0", "6", "3.5", "many"):
            response = self.client.post(self.page + "review/", {"rating": rating, "text": "Hm."})
            self.assertEqual(response.status_code, 200, rating)
            self.assertIn("invalid-feedback", response.content.decode())
        self.assertFalse(AppReview.objects.exists())

    def test_the_figures_are_the_reviews_and_the_listing_is_untouched(self):
        before = App.objects.get(pk=self.app.pk).updated
        for user, rating in ((self.jonas, 5), (self.sofia, 4), (self.tomas, 4)):
            self.write(user, rating)
        self.assertEqual(self.rated(), (3, "4.3"))
        self.assertEqual(self.app.updated, before)
        self.assertEqual([(row["stars"], row["count"], row["percent"]) for row in services.distribution(self.app)], [(5, 1, 33), (4, 2, 67), (3, 0, 0), (2, 0, 0), (1, 0, 0)])

    def test_nobody_reviews_what_is_theirs(self):
        for email, said in (("dev@example.org", "You publish MyApp"), ("operator@example.org", "own team does not review")):
            self.sign_in(email)
            self.assertIn(said, self.text(self.page))
            self.assertIn(said, self.text(self.page + "review/"))
            self.post(self.page + "review/", {"rating": "5"})
        self.assertFalse(AppReview.objects.exists())

    def test_what_somebody_writes_is_a_text_and_nothing_else(self):
        self.write(self.jonas, 1, title="</script><b>x", text='<script>alert("x")</script>', name="<i>J</i>")
        page = self.text(self.page)
        self.assertNotIn("<script>alert", page)
        self.assertNotIn("</script><b>x", page)
        self.assertNotIn("<i>J</i>", page)
        self.assertEqual(self.schema()["review"][0]["reviewBody"], '<script>alert("x")</script>')

    def test_an_app_that_is_not_in_the_store_has_no_reviews(self):
        self.sign_in("jonas@example.net")
        App.objects.filter(pk=self.app.pk).update(suspended=True)
        for path in ("review/", "reviews/"):
            self.assertEqual(self.client.get(self.page + path).status_code, 404)

    def test_an_erased_account_leaves_its_stars_and_not_its_name(self):
        self.write(self.jonas, 4, text="Fine.")
        closure.erase(self.jonas)
        self.assertEqual(AppReview.objects.get().name, "Former user")
        self.assertEqual(self.rated(), (1, "4.0"))
        self.assertNotIn("Jonas", self.text(self.page))


class ListTests(ReviewCase):
    def test_the_order_the_filters_and_the_pages(self):
        good, bad = self.write(self.jonas, 5, text="Good."), self.write(self.sofia, 2, text="Bad.")
        services.vote(good, self.tomas)
        self.assertEqual(list(services.listed(self.app)), [good, bad])
        self.assertEqual(list(services.listed(self.app, "new")), [bad, good])
        self.assertEqual(list(services.listed(self.app, "critical")), [bad])
        whole = self.page + "reviews/"
        self.assertNotIn("Good.", self.text(whole + "?stars=2"))
        self.assertIn("No such review", self.text(whole + "?stars=1"))
        self.assertIn("Good.", self.text(whole + "?sort=nonsense&stars=9&page=x"))
        self.assertIn(f'<link rel="canonical" href="{ROOT}{whole}">', self.text(whole + "?sort=new"))
        self.assertIn("noindex", self.text(whole + "?stars=2"))

    def test_an_app_without_a_review_asks_for_the_first(self):
        page = self.text(self.page)
        self.assertIn("Write the first review", page)
        self.assertIn("review/?rating=5", page)
        self.assertIn("noindex", self.text(self.page + "reviews/"))

    def test_the_lists_show_and_sort_by_the_rating(self):
        self.make_release(self.make_app(self.publisher, "org.acme.other", name="Other"))
        self.assertNotIn("Rated", self.text("/apps/"))
        self.write(self.jonas, 4)
        page = self.text("/apps/?sort=rating")
        self.assertIn("Rated", page)
        self.assertLess(page.index("MyApp"), page.index("Other"))

    def test_helpful_is_one_mark_for_each_account(self):
        review = self.write(self.jonas, text="Good.")
        there = f"{self.page}reviews/{review.pk}/helpful/"
        self.assertRedirects(self.client.post(there), f"/account/signin/?next={self.page}%23review-{review.pk}")
        self.sign_in("sofia@example.net")
        self.assertRedirects(self.client.post(there), f"{self.page}#review-{review.pk}")
        review.refresh_from_db()
        self.assertEqual(review.helpful, 1)
        self.assertIn('aria-pressed="true"', self.text(self.page))
        self.assertRedirects(self.client.post(there, {"from": "all"}), f"{self.page}reviews/#review-{review.pk}")
        self.sign_in("jonas@example.net")
        self.client.post(there)   # their own
        review.refresh_from_db()
        self.assertEqual(review.helpful, 0)
        self.assertEqual(self.client.get(there).status_code, 405)


class SchemaTests(ReviewCase):
    def test_no_rating_is_claimed_without_a_review(self):
        said = self.schema()
        self.assertEqual((said["@type"], said["name"], said["applicationCategory"], said["softwareVersion"], said["operatingSystem"]),
                         ("SoftwareApplication", "MyApp", "UtilitiesApplication", "1.2.0", "Linux"))
        self.assertEqual(said["offers"], {"@type": "Offer", "price": "0", "priceCurrency": "EUR"})
        self.assertNotIn("aggregateRating", said)
        self.assertNotIn("review", said)

    def test_the_rating_is_the_one_on_the_page(self):
        self.write(self.jonas, 5, title="Good", text="Very.")
        gone = self.write(self.sofia, 1, text="Spam.")
        self.write(self.tomas, 4)
        services.remove(gone, self.operator, "Spam")
        said = self.schema()
        self.assertEqual(said["aggregateRating"], {"@type": "AggregateRating", "ratingValue": "4.5", "ratingCount": 2, "bestRating": 5, "worstRating": 1})
        self.assertEqual([(r["author"]["name"], r["reviewRating"]["ratingValue"], r.get("name")) for r in said["review"]], [("Jonas M.", 5, "Good"), ("Tomas", 4, None)])

    def test_every_category_has_a_name_google_knows(self):
        from ultrastore_portal.store import constants
        from ultrastore_portal.web import seo
        self.assertEqual(set(seo.APPLICATION_CATEGORIES), set(constants.CATEGORY_NAMES))

    def test_the_catalog_carries_the_rating_from_the_next_day_on(self):
        self.assertNotIn("rating", self.catalog()["apps"][0])
        catalogs = CatalogSnapshot.objects.count()
        self.sign_in("jonas@example.net")
        self.post(self.page + "review/", {"rating": "4"})
        self.assertEqual(CatalogSnapshot.objects.count(), catalogs, "a star does not send every machine for a new catalog")
        out = io.StringIO()
        call_command("reviews", "maintain", stdout=out)
        self.assertIn("published", out.getvalue())
        self.assertEqual(self.catalog()["apps"][0]["rating"], {"average": "4.0", "count": 1})
        call_command("reviews", "maintain", stdout=out)
        self.assertEqual(CatalogSnapshot.objects.count(), catalogs + 1)
        self.assertEqual(self.client.get(f"/v1/apps/{self.app.app_id}").json()["rating"], {"average": "4.0", "count": 1})
        self.assertTrue(catalog.verify(bytes(catalog.latest_snapshot().body), catalog.latest_snapshot().signature, catalog.latest_snapshot().public_key))


class LookingAfterTests(ReviewCase):
    def test_the_publisher_replies_and_nobody_elses_does(self):
        review = self.write(self.jonas, 2, title="Crashes")
        self.make_publisher("bolt@example.org", "bolt")
        there = f"/console/reviews/apps/{review.pk}/reply/"
        self.sign_in("bolt@example.org")
        self.assertEqual(self.client.post(there, {"reply": "Ha."}).status_code, 404)
        self.sign_in("dev@example.org")
        self.assertIn("Crashes", self.text("/console/reviews/"))
        self.client.post(there, {"reply": "Mended in 1.2.1."})
        self.assertIn("Acme replied", self.text(self.page))
        self.client.post(there, {"reply": " "})
        self.assertNotIn("replied", self.text(self.page))

    def test_a_reported_review_is_looked_at_and_taken_off_the_page(self):
        review = self.write(self.jonas, 1, title="Buy my watches", text="Cheap.")
        self.write(self.sofia, 5)
        self.assertContains(self.client.post(f"{self.page}reviews/{review.pk}/report/", {"kind": "spam", "text": "Watches"}), "the report is with the operator")
        report = Report.objects.get()
        self.assertEqual((report.target_kind, services.named(report.target)), ("review", review))
        self.sign_in("operator@example.org")
        there = f"/operator/reviews/{review.pk}/"
        self.assertIn(there, self.text(f"/operator/reports/{report.pk}/"))
        self.post(there, {"action": "remove", "reason": ""})   # not without a reason
        self.assertEqual(self.rated(), (2, "3.0"))
        mail.outbox.clear()
        self.post(there, {"action": "remove", "reason": "It is an advertisement."})
        self.assertEqual(self.rated(), (1, "5.0"))
        self.assertNotIn("watches", self.text(self.page))
        self.assertEqual((mail.outbox[0].to, "It is an advertisement." in mail.outbox[0].body), (["jonas@example.net"], True))
        self.assertEqual(AuditEntry.objects.get(action="review.remove").target, review.target)
        # Its writer reads why, and neither writes it again nor deletes it to start over.
        self.sign_in("jonas@example.net")
        self.assertIn("It is an advertisement.", self.text(self.page))
        self.post(self.page + "review/", {"rating": "1", "text": "Watches!"})
        self.post(self.page + "review/", {"action": "delete"})
        review.refresh_from_db()
        self.assertEqual((review.text, review.removed_at is None), ("Cheap.", False))
        self.sign_in("operator@example.org")
        self.post(there, {"action": "restore"})
        self.assertEqual(self.rated(), (2, "3.0"))

    def test_only_who_handles_reports_removes_one(self):
        review = self.write(self.jonas)
        there = f"/operator/reviews/{review.pk}/"
        User.objects.create_user("rita@example.org", PASSWORD, is_staff=True, email_verified=True, operator_roles=["auditor"])
        for email in ("rita@example.org", "sofia@example.net", "dev@example.org"):
            self.sign_in(email)
            self.post(there, {"action": "remove", "reason": "No."})
            self.assertEqual(self.rated(), (1, "5.0"), email)
            self.assertNotIn("Moderate", self.text(self.page))


class BoughtTests(BillingCase):
    def setUp(self):
        super().setUp()
        self.kim, self.lee = (User.objects.create_user(f"{name}@example.net", PASSWORD, name=name.title(), email_verified=True) for name in ("kim", "lee"))
        self.paid = App.objects.get(app_id="org.acme.paid")

    def buys(self, user, **how):
        billing.apply(billing.test_report(billing.create_order(self.paid.app_id, **how or {"buyer": user})))

    def test_a_paid_app_is_reviewed_by_who_paid(self):
        App.objects.filter(pk=self.paid.pk).update(trial_days=0)
        self.paid.refresh_from_db()
        self.assertIn("people who bought it", services.refusal(self.paid, self.lee))
        self.buys(self.kim)
        self.assertTrue(services.write(self.paid, self.kim, rating=5)[0].bought)
        self.buys(self.lee, email="lee@example.net")   # signed out, with the account's own address
        self.assertEqual(services.refusal(self.paid, self.lee), "")
        self.assertIn("Verified purchase", self.client.get(self.paid.get_absolute_url()).content.decode())

    def test_who_tries_it_first_reviews_it_without_the_mark(self):
        App.objects.filter(pk=self.paid.pk).update(trial_days=30)
        self.paid.refresh_from_db()
        self.assertFalse(services.write(self.paid, self.lee, rating=3)[0].bought)


@override_settings(ACCOUNT_URL="https://account.ultraos.eu")
class TwoHostsTests(ReviewCase):
    def test_a_sign_in_comes_back_to_the_form(self):
        there = self.page + "review/?rating=3"
        response = self.client.get(there)
        self.assertTrue(response["Location"].startswith("/account/signin/?next="), response["Location"])
