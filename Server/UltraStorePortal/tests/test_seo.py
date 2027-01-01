"""What a search engine reads: the pages' names, their one address, what is
kept out of an index, and the sitemap (web/seo.py, web/storefront.py)."""

from __future__ import annotations

import datetime as dt
import json
import re
from unittest import mock

from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.news.models import Post
from ultrastore_portal.store.models import App

from .test_portal import ROOT, PortalCase

NOINDEX = '<meta name="robots" content="noindex">'


class SeoCase(PortalCase):
    def setUp(self):
        super().setUp()
        self.publisher = self.make_publisher()
        self.app = self.make_app(self.publisher)
        self.make_release(self.app)

    def page(self, path: str) -> str:
        response = self.client.get(path)
        self.assertEqual(response.status_code, 200, path)
        return response.content.decode()

    def canonical(self, path: str) -> str:
        found = re.findall(r'<link rel="canonical" href="([^"]*)">', self.page(path))
        self.assertLessEqual(len(found), 1, path)
        return found[0] if found else ""

    def title(self, path: str) -> str:
        return re.search(r"<title>(.*?)</title>", self.page(path)).group(1)

    def structured(self, path: str) -> list[dict]:
        return [json.loads(text) for text in re.findall(r'<script type="application/ld\+json">(.*?)</script>', self.page(path), re.S)]


class TitleTests(SeoCase):
    def test_the_front_page_is_named_after_the_store(self):
        self.assertEqual(self.title("/"), "UltraStore - apps for Linux, Windows and macOS")
        self.assertIn({"@context": "https://schema.org", "@type": "WebSite", "name": "UltraStore", "url": ROOT + "/"}, self.structured("/"))

    @override_settings(ACCOUNT_URL="https://account.ultraos.eu", ACCOUNT_NAME="ULTRA OS account")
    def test_a_store_page_never_carries_the_accounts_name(self):
        # The front page was "ULTRA OS account" in every search result once the account had a host of its own.
        for path in ("/", "/apps/", "/games/", f"/apps/{self.app.app_id}/", f"/apps/{self.app.app_id}/report/"):
            title = self.title(path)
            self.assertIn("UltraStore", title, path)
            self.assertNotIn("ULTRA OS account", title, path)

    def test_every_public_page_has_one_heading_and_words_of_its_own(self):
        seen = set()
        for path in ("/", "/apps/", "/category/utilities/", "/games/", f"/apps/{self.app.app_id}/", "/publisher/acme/", "/news/"):
            page = self.page(path)
            self.assertEqual(len(re.findall(r"<h1[ >]", page)), 1, path)
            description = re.search(r'<meta name="description" content="([^"]*)">', page).group(1)
            self.assertTrue(description, path)
            self.assertNotIn(description, seen, path)
            seen.add(description)


class CanonicalTests(SeoCase):
    def test_a_page_names_its_one_address(self):
        app = f"/apps/{self.app.app_id}/"
        for path, wanted in {"/": "/", app: app, app + "?ref=anna&utm_source=mail": app, "/apps/": "/apps/", "/apps/?sort=name": "/apps/",
                             "/category/utilities/": "/category/utilities/", "/category/utilities/?sort=new": "/category/utilities/",
                             "/apps/?category=utilities": "/category/utilities/", "/publisher/acme/": "/publisher/acme/", "/terms/": "/terms/"}.items():
            with self.subTest(path=path):
                self.assertEqual(self.canonical(path), ROOT + wanted)
                self.assertNotIn(NOINDEX, self.page(path))

    def test_a_long_lists_second_page_is_its_own(self):
        self.make_release(self.make_app(self.publisher, "org.acme.second", name="Second"))
        cut = mock.patch("ultrastore_portal.web.storefront.PAGE_SIZE", 1)
        cut.start()
        self.addCleanup(cut.stop)
        self.assertEqual(self.canonical("/apps/?page=2"), ROOT + "/apps/?page=2")
        self.assertEqual(self.canonical("/apps/?page=1"), ROOT + "/apps/")
        self.assertEqual(self.canonical("/apps/?page=99"), ROOT + "/apps/?page=2")   # what the page shows, not what was asked for

    def test_a_games_genre_has_one_page(self):
        self.make_release(self.make_app(self.publisher, "org.acme.game", name="Game", category="games", game_genre="puzzle"))
        self.assertEqual(self.canonical("/games/puzzle/"), ROOT + "/games/puzzle/")
        self.assertEqual(self.canonical("/category/games/?genre=puzzle"), ROOT + "/games/puzzle/")

    def test_a_search_stays_out_of_the_index(self):
        for path in ("/apps/?q=fine", "/apps/?q=zzz", "/category/utilities/?q=fine", "/apps/?price=free", "/apps/?category=no%20such", "/category/office/",
                     "/games/", "/market/", "/market/browse/?q=x", "/basket/", f"/apps/{self.app.app_id}/report/"):
            with self.subTest(path=path):
                self.assertEqual(self.page(path).count(NOINDEX), 1)
                self.assertEqual(self.canonical(path), "")

    def test_an_unlisted_app_stays_out_of_the_index(self):
        App.objects.filter(pk=self.app.pk).update(visibility="unlisted")
        self.assertEqual(self.page(f"/apps/{self.app.app_id}/").count(NOINDEX), 1)

    def test_a_crawler_may_read_what_it_is_told_to_leave_out(self):
        # A page robots.txt closes is never read, so its noindex is never seen.
        self.assertNotIn("/apps", self.client.get("/robots.txt").content.decode())


class SitemapTests(SeoCase):
    def rows(self) -> dict[str, str]:
        text = self.client.get("/sitemap.xml").content.decode()
        found = re.findall(r"<url><loc>([^<]*)</loc><lastmod>([^<]*)</lastmod></url>", text)
        self.assertEqual(len(found), len(dict(found)), "an address is named once")
        return {loc.removeprefix(ROOT): day for loc, day in found}

    def test_it_names_every_page_an_index_should_have(self):
        self.make_release(self.make_app(self.publisher, "org.acme.game", name="Game", category="games", game_genre="puzzle"))
        Post.objects.create(title="Out", slug="out", summary="It is out", body="Out.", category="release", published_at=timezone.now())
        rows = self.rows()
        self.assertEqual(set(rows), {"/", "/apps/", "/category/utilities/", "/category/games/", "/games/", "/games/puzzle/", "/publisher/acme/", "/news/",
                                     "/news/out/", "/terms/", f"/apps/{self.app.app_id}/", "/apps/org.acme.game/"})
        for path in rows:
            self.assertEqual(self.canonical(path), ROOT + path, "what the sitemap names is what the page calls itself")

    def test_the_dates_are_the_contents_and_not_todays(self):
        App.objects.filter(pk=self.app.pk).update(last_published=dt.datetime(2026, 3, 4, 12, tzinfo=dt.timezone.utc))
        rows = self.rows()
        for path in ("/", "/apps/", "/category/utilities/", "/publisher/acme/", f"/apps/{self.app.app_id}/"):
            self.assertEqual(rows[path], "2026-03-04", path)
