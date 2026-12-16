"""ULTRA OS News (news/): the operator writes and publishes, everybody
reads - the pages, the Atom feed and the JSON service the desktop's widget
reads; a draft, a scheduled post and an ended one stay off the lists."""

from __future__ import annotations

import datetime as dt

from django.contrib.auth import get_user_model
from django.core.cache import cache
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts.roles import allowed
from ultrastore_portal.news import services
from ultrastore_portal.news.models import Post
from ultrastore_portal.store.models import AuditEntry

User = get_user_model()
PASSWORD = "a long enough password"
STORE = "https://store.example"


class NewsCase(TestCase):
    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL="")
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        self.alex = User.objects.create_user("alex@example.org", PASSWORD, name="Alex", email_verified=True, is_staff=True, operator_role="admin")
        self.ada = User.objects.create_user("ada@example.org", PASSWORD, name="Ada", email_verified=True, is_staff=True, operator_role="auditor")
        self.dana = User.objects.create_user("dana@example.org", PASSWORD, name="Dana", email_verified=True)
        now = timezone.now()
        self.old = Post.objects.create(slug="old", title="Older news", summary="Before.", published_at=now - dt.timedelta(days=3))
        self.new = Post.objects.create(slug="new", title="ULTRA OS 1.2 is out", summary="What is new.", category=Post.RELEASE,
                                       published_at=now - dt.timedelta(hours=1))
        self.pin = Post.objects.create(slug="pin", title="Security notice", summary="Update now.", category=Post.SECURITY,
                                       pinned=True, published_at=now - dt.timedelta(days=10))
        self.draft = Post.objects.create(slug="draft", title="Draft", summary="Not yet.")
        self.later = Post.objects.create(slug="later", title="Later", summary="Tomorrow.", published_at=now + dt.timedelta(days=1))
        self.over = Post.objects.create(slug="over", title="Maintenance", summary="Done.", published_at=now - dt.timedelta(days=2),
                                        expires_at=now - dt.timedelta(hours=2))

    def signin(self, user):
        self.client.logout()
        self.client.post("/account/signin/", {"username": user.email, "password": PASSWORD})

    # -- reading -------------------------------------------------------------
    def test_the_json_service_lists_the_live_posts_pinned_first(self):
        answer = self.client.get("/news/v1/posts")
        self.assertEqual(answer.status_code, 200)
        body = answer.json()
        self.assertEqual(body["title"], "ULTRA OS News")
        self.assertEqual([p["slug"] for p in body["posts"]], ["pin", "new", "old"])
        first = body["posts"][0]
        self.assertEqual((first["category"], first["category_name"], first["pinned"]), ("security", "Security", True))
        self.assertEqual(first["url"], STORE + "/news/pin/")
        self.assertEqual(first["link"], STORE + "/news/pin/")
        self.assertTrue(first["published"].endswith("Z"))
        self.assertEqual(answer["Access-Control-Allow-Origin"], "*")

    def test_a_category_and_a_limit(self):
        self.assertEqual([p["slug"] for p in self.client.get("/news/v1/posts?category=release").json()["posts"]], ["new"])
        self.assertEqual(len(self.client.get("/news/v1/posts?limit=1").json()["posts"]), 1)
        self.assertEqual(self.client.get("/news/v1/posts?category=gossip").status_code, 400)
        self.assertEqual(self.client.get("/news/v1/posts?limit=many").status_code, 400)
        self.assertEqual(len(self.client.get("/news/v1/categories").json()), len(Post.CATEGORIES))

    def test_not_modified_for_the_same_etag(self):
        tag = self.client.get("/news/v1/posts")["ETag"]
        self.assertEqual(self.client.get("/news/v1/posts", HTTP_IF_NONE_MATCH=tag).status_code, 304)
        self.new.title = "Changed"
        self.new.save()
        self.assertEqual(self.client.get("/news/v1/posts", HTTP_IF_NONE_MATCH=tag).status_code, 200)

    def test_the_atom_feed(self):
        answer = self.client.get("/news/feed.atom")
        self.assertEqual(answer.status_code, 200)
        self.assertTrue(answer["Content-Type"].startswith("application/atom+xml"))
        text = answer.content.decode()
        self.assertIn("<title>ULTRA OS 1.2 is out</title>", text)
        self.assertIn('<category term="security"', text)
        self.assertNotIn("Draft", text)
        self.assertNotIn("Maintenance", text)

    def test_the_pages(self):
        listing = self.client.get("/news/").content.decode()
        self.assertIn("ULTRA OS 1.2 is out", listing)
        self.assertNotIn("Tomorrow.", listing)
        self.assertEqual(self.client.get("/news/new/").status_code, 200)
        self.assertEqual(self.client.get("/news/over/").status_code, 200)   # ended: off the lists, still at its address
        self.assertEqual(self.client.get("/news/draft/").status_code, 404)
        self.assertEqual(self.client.get("/news/later/").status_code, 404)
        self.signin(self.ada)
        self.assertEqual(self.client.get("/news/draft/").status_code, 200)   # the staff see it ahead
        self.assertIn("/news/new/", self.client.get("/sitemap.xml").content.decode())

    # -- writing -------------------------------------------------------------
    def test_who_may_write(self):
        self.assertTrue(allowed("admin", "news.post") and allowed("reviewer", "news.post"))
        self.assertFalse(allowed("support", "news.post") or allowed("auditor", "news.post"))
        self.signin(self.dana)
        self.assertEqual(self.client.get("/operator/news/").status_code, 403)
        self.signin(self.ada)
        self.assertEqual(self.client.get("/operator/news/").status_code, 200)
        self.client.post(f"/operator/news/{self.draft.pk}/publish/")
        self.draft.refresh_from_db()
        self.assertIsNone(self.draft.published_at)

    def test_write_and_publish(self):
        self.signin(self.alex)
        answer = self.client.post("/operator/news/new/", {"title": "Welcome to ULTRA OS", "slug": "", "category": "announcement",
                                                          "summary": "The first post.", "body": "One.\n\nTwo.", "link": "",
                                                          "published_at": "", "expires_at": "", "publish": "1"})
        self.assertRedirects(answer, "/operator/news/", fetch_redirect_response=False)
        post = Post.objects.get(slug="welcome-to-ultra-os")
        self.assertEqual((post.state, post.author_name), ("live", "Alex"))
        self.assertIn("welcome-to-ultra-os", [p["slug"] for p in self.client.get("/news/v1/posts").json()["posts"]])
        self.assertTrue(AuditEntry.objects.filter(action="news.publish", target="welcome-to-ultra-os").exists())

        self.client.post(f"/operator/news/{post.pk}/unpublish/")
        post.refresh_from_db()
        self.assertEqual(post.state, "draft")
        self.client.post(f"/operator/news/{post.pk}/pin/")
        post.refresh_from_db()
        self.assertTrue(post.pinned)
        self.client.post(f"/operator/news/{post.pk}/delete/")
        self.assertFalse(Post.objects.filter(pk=post.pk).exists())

    def test_a_form_that_does_not_add_up(self):
        self.signin(self.alex)
        answer = self.client.post("/operator/news/new/", {"title": "X", "slug": "new", "category": "announcement", "summary": "S",
                                                          "published_at": "2026-12-10T10:00", "expires_at": "2026-12-09T10:00"})
        self.assertEqual(answer.status_code, 200)
        self.assertContains(answer, "Another post has this address.")
        self.assertContains(answer, "After the publication.")

    def test_the_slug_is_unique(self):
        self.assertEqual(services.unique_slug("Older news"), "older-news")
        Post.objects.create(slug="older-news", title="x", summary="y")
        self.assertEqual(services.unique_slug("Older news"), "older-news-2")
