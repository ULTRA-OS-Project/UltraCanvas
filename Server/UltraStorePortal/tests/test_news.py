"""ULTRA OS News (news/): the operator writes and publishes, everybody
reads - the pages, the Atom feed and the JSON service the desktop's widget
reads; a draft, a scheduled post and an ended one stay off the lists."""

from __future__ import annotations

import datetime as dt
import io
import json
import shutil
import tempfile
from pathlib import Path

from django.contrib.auth import get_user_model
from django.core.cache import cache
from django.core.files.uploadedfile import SimpleUploadedFile
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts.roles import allowed
from ultrastore_portal.news import services
from ultrastore_portal.news.models import Post, PostImage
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
        self.alex = User.objects.create_user("alex@example.org", PASSWORD, name="Alex", email_verified=True, is_staff=True, operator_roles=["admin"])
        self.ada = User.objects.create_user("ada@example.org", PASSWORD, name="Ada", email_verified=True, is_staff=True, operator_roles=["auditor"])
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
        self.assertEqual(self.client.get("/news/draft/").status_code, 200)   # who reads the news area sees it ahead
        for role, code in (("finance", 404), ("auditor", 200)):
            User.objects.filter(pk=self.ada.pk).update(operator_roles=[role])
            self.client.force_login(User.objects.get(pk=self.ada.pk))
            self.assertEqual(self.client.get("/news/draft/").status_code, code, role)
        User.objects.filter(pk=self.ada.pk).update(second_factor_due=timezone.localdate())   # the days for a second factor are over
        self.assertEqual(self.client.get("/news/draft/").status_code, 404)
        self.client.force_login(self.alex)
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


class NewsAdminServiceCase(TestCase):
    """The team's JSON service, as ULTRA OS News Admin speaks it: an
    operator signs in at /v1/operators/signin and sends the session as the
    bearer."""

    def setUp(self):
        override = override_settings(BASE_URL=STORE, ACCOUNT_URL="")
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        User.objects.create_user("rita@example.org", PASSWORD, name="Rita", email_verified=True, is_staff=True, operator_roles=["reviewer"])
        User.objects.create_user("ada@example.org", PASSWORD, name="Ada", email_verified=True, is_staff=True, operator_roles=["auditor"])

    def bearer(self, email: str) -> dict:
        answer = self.client.post("/v1/operators/signin", json.dumps({"email": email, "password": PASSWORD}), content_type="application/json")
        return {"HTTP_AUTHORIZATION": "Bearer " + answer.json()["token"]}

    def call(self, method: str, path: str, who: dict, body=None):
        send = getattr(self.client, method)
        return send(path, json.dumps(body) if body is not None else None, content_type="application/json", **who) if method != "get" \
            else send(path, **who)

    def test_no_session_no_service(self):
        self.assertEqual(self.client.get("/news/v1/admin/posts").status_code, 401)
        self.assertEqual(self.client.get("/news/v1/admin/me", HTTP_AUTHORIZATION="Bearer nonsense").status_code, 401)

    def test_write_schedule_publish_withdraw_delete(self):
        rita = self.bearer("rita@example.org")
        me = self.call("get", "/news/v1/admin/me", rita).json()
        self.assertEqual((me["name"], me["role"], me["may_write"]), ("Rita", "reviewer", True))

        made = self.call("post", "/news/v1/admin/posts", rita, {"title": "ULTRA OS 1.3", "summary": "Out today.", "body": "Lots.",
                                                                  "category": "release"})
        self.assertEqual(made.status_code, 201, made.content)
        post = made.json()
        self.assertEqual((post["slug"], post["state"], post["author"], post["body"]), ("ultra-os-13", "draft", "Rita", "Lots."))
        self.assertEqual(self.client.get("/news/v1/posts").json()["posts"], [])

        later = "2099-01-01T09:00:00Z"
        changed = self.call("put", f"/news/v1/admin/posts/{post['id']}", rita, {"published_at": later, "pinned": True}).json()
        self.assertEqual((changed["state"], changed["published"], changed["pinned"], changed["title"]), ("scheduled", later, True, "ULTRA OS 1.3"))

        live = self.call("post", f"/news/v1/admin/posts/{post['id']}/publish", rita, {}).json()
        self.assertEqual(live["state"], "live")
        self.assertEqual([p["slug"] for p in self.client.get("/news/v1/posts").json()["posts"]], ["ultra-os-13"])

        listed = self.call("get", "/news/v1/admin/posts?state=live", rita).json()
        self.assertEqual(listed["total"], 1)
        self.assertEqual(self.call("get", "/news/v1/admin/posts?q=nothing-like-this", rita).json()["total"], 0)

        self.assertEqual(self.call("post", f"/news/v1/admin/posts/{post['id']}/unpublish", rita, {}).json()["state"], "draft")
        self.assertEqual(self.call("delete", f"/news/v1/admin/posts/{post['id']}", rita).status_code, 200)
        self.assertEqual(self.call("get", f"/news/v1/admin/posts/{post['id']}", rita).status_code, 404)
        self.assertEqual(list(AuditEntry.objects.filter(target_kind="news").order_by("id").values_list("action", flat=True)),
                         ["news.create", "news.edit", "news.publish", "news.unpublish", "news.delete"])

    def test_publish_on_create_and_refusals(self):
        rita = self.bearer("rita@example.org")
        made = self.call("post", "/news/v1/admin/posts", rita, {"title": "Now", "summary": "S", "publish": True}).json()
        self.assertEqual(made["state"], "live")
        self.assertEqual(self.call("post", "/news/v1/admin/posts", rita, {"title": "No summary"}).status_code, 400)
        bad = self.call("post", "/news/v1/admin/posts", rita, {"title": "T", "summary": "S", "published_at": "tomorrow"})
        self.assertEqual((bad.status_code, bad.json()["error"]), (400, "bad_request"))
        clash = self.call("post", "/news/v1/admin/posts", rita, {"title": "T", "summary": "S", "slug": "now"})
        self.assertIn("Another post has this address", clash.json()["error_description"])

        ada = self.bearer("ada@example.org")
        self.assertFalse(self.call("get", "/news/v1/admin/me", ada).json()["may_write"])
        self.assertEqual(self.call("get", "/news/v1/admin/posts", ada).json()["total"], 1)
        self.assertEqual(self.call("post", "/news/v1/admin/posts", ada, {"title": "T", "summary": "S"}).status_code, 403)
        self.assertEqual(self.call("delete", f"/news/v1/admin/posts/{made['id']}", ada).status_code, 403)


def png(width: int = 640, height: int = 360, colour=(40, 120, 200)) -> bytes:
    from PIL import Image
    out = io.BytesIO()
    Image.new("RGB", (width, height), colour).save(out, format="PNG")
    return out.getvalue()


class NewsPictureCase(NewsAdminServiceCase):
    """A post's pictures: uploaded by the team, converted like the store's,
    the cover in the feeds and on the pages, the others in the text."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ultrastore-news-test-"))
        self.addCleanup(shutil.rmtree, self.folder, True)
        media = override_settings(MEDIA_ROOT=self.folder / "media")
        media.enable()
        self.addCleanup(media.disable)
        super().setUp()

    def upload(self, who, post_id: int, data: bytes, caption: str = "", name: str = "shot.png"):
        return self.client.post(f"/news/v1/admin/posts/{post_id}/pictures",
                                {"image": SimpleUploadedFile(name, data, content_type="image/png"), "caption": caption}, **who)

    def test_cover_and_pictures_in_the_text(self):
        rita = self.bearer("rita@example.org")
        post = self.call("post", "/news/v1/admin/posts", rita, {"title": "With pictures", "summary": "Look.", "publish": True}).json()
        added = self.upload(rita, post["id"], png(), "The new desktop")
        self.assertEqual(added.status_code, 201, added.content)
        cover = added.json()
        self.assertEqual((cover["caption"], cover["width"], cover["height"]), ("The new desktop", 640, 360))
        self.assertTrue(cover["url"].startswith(STORE + "/media/news/") and cover["url"].endswith(".webp"), cover["url"])
        self.assertEqual(cover["markup"], f"![The new desktop](picture:{cover['id']})")
        image = PostImage.objects.get(pk=cover["id"])
        self.assertTrue(image.image.name.endswith(".webp"))   # the upload itself is never published
        second = self.upload(rita, post["id"], png(800, 600, (200, 60, 60)), "A chart").json()

        # The cover, and a picture in the text; one of another post's is left out.
        other = Post.objects.create(slug="other", title="Other", summary="x")
        stranger = PostImage.objects.create(post=other, image=SimpleUploadedFile("a.png", png(), content_type="image/png"))
        body = f"First paragraph.\n\n{second['markup']}\n\n![x](picture:{stranger.pk})\nLast paragraph."
        saved = self.call("put", f"/news/v1/admin/posts/{post['id']}", rita, {"cover": cover["id"], "body": body}).json()
        self.assertEqual(saved["cover"], cover["id"])
        self.assertEqual(saved["image"]["id"], cover["id"])
        self.assertEqual([p["id"] for p in saved["pictures"]], [cover["id"], second["id"]])
        kinds = [(b["kind"], b.get("caption") or b.get("text")) for b in services.blocks(Post.objects.get(pk=post["id"]))]
        self.assertEqual(kinds, [("text", "First paragraph."), ("picture", "A chart"), ("text", "Last paragraph.")])

        # The desktops and the feed readers get the cover.
        feed = self.client.get("/news/v1/posts").json()["posts"]
        self.assertEqual(feed[0]["image"]["id"], cover["id"])
        self.assertTrue(feed[0]["image"]["small"].endswith(".webp"))
        self.assertIn('rel="enclosure" type="image/webp"', self.client.get("/news/feed.atom").content.decode())
        page = self.client.get(f"/news/{saved['slug']}/").content.decode()
        self.assertIn("news-cover", page)
        self.assertIn("<figcaption>A chart</figcaption>", page)
        self.assertNotIn("picture:", page)
        self.assertIn("news-thumb", self.client.get("/news/").content.decode())

        # Another post's picture is no cover; the auditor uploads nothing.
        refused = self.call("put", f"/news/v1/admin/posts/{post['id']}", rita, {"cover": stranger.pk})
        self.assertEqual(refused.status_code, 400)
        self.assertEqual(self.upload(self.bearer("ada@example.org"), post["id"], png()).status_code, 403)

        # A caption changed; the cover removed leaves the post without one.
        self.assertEqual(self.call("put", f"/news/v1/admin/pictures/{second['id']}", rita, {"caption": "The chart"}).json()["caption"], "The chart")
        self.assertEqual(self.call("delete", f"/news/v1/admin/pictures/{cover['id']}", rita).status_code, 200)
        self.assertIsNone(Post.objects.get(pk=post["id"]).cover)
        self.assertIsNone(self.client.get("/news/v1/posts").json()["posts"][0]["image"])
        actions = list(AuditEntry.objects.filter(target_kind="news", action__startswith="news.picture").values_list("action", flat=True))
        self.assertEqual(sorted(actions), ["news.picture.add", "news.picture.add", "news.picture.remove"])

    def test_what_is_no_picture(self):
        rita = self.bearer("rita@example.org")
        post = self.call("post", "/news/v1/admin/posts", rita, {"title": "T", "summary": "S"}).json()
        refused = self.upload(rita, post["id"], b"not a picture at all")
        self.assertEqual((refused.status_code, refused.json()["error"]), (400, "invalid"))
        self.assertEqual(self.client.post(f"/news/v1/admin/posts/{post['id']}/pictures", {}, **rita).status_code, 400)
        self.assertEqual(self.upload(rita, 99999, png()).status_code, 404)

    def test_the_operator_page(self):
        self.client.force_login(User.objects.get(email="rita@example.org"))
        post = Post.objects.create(slug="op", title="Operator", summary="s")
        answer = self.client.post(f"/operator/news/{post.pk}/picture/add/",
                                  {"image": SimpleUploadedFile("a.png", png(), content_type="image/png"), "caption": "Hi", "cover": "on"})
        self.assertEqual(answer.status_code, 302)
        post.refresh_from_db()
        self.assertIsNotNone(post.cover)
        page = self.client.get(f"/operator/news/{post.pk}/").content.decode()
        self.assertIn(f"![Hi](picture:{post.cover.pk})", page)
        self.client.post(f"/operator/news/{post.pk}/picture/remove/", {"picture": post.cover.pk})
        post.refresh_from_db()
        self.assertIsNone(post.cover)
        self.assertFalse(post.images.exists())
