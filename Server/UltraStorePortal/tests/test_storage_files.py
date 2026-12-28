"""Cloud storage's files, against a storage on this machine
(s3_stand_in.py): stored and fetched through links, the limit, the tree,
what is deleted, an account that leaves, and the bucket's own check."""

from __future__ import annotations

import datetime as dt
import io
import urllib.error
import urllib.request

from django.core.management import CommandError, call_command
from django.test import SimpleTestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.identity.models import Client
from ultrastore_portal.storage import files, objects, services
from ultrastore_portal.storage.models import SharedFile, StoredContent, StoredItem
from ultrastore_portal.store.models import AuditEntry

from . import s3_stand_in
from .test_portal import PASSWORD, ROOT, User
from .test_storage import StorageCase

MB = 1024 ** 2


def follow(link: dict, body: bytes | None = None, **changed) -> tuple[int, bytes, dict]:
    """What an application does with a link."""
    headers = {name: value for name, value in {**link["headers"], **changed}.items() if value is not None}
    request = urllib.request.Request(link["url"], data=body, method=link["method"], headers=headers)
    try:
        with urllib.request.urlopen(request, timeout=10) as answer:
            return answer.status, answer.read(), dict(answer.headers)
    except urllib.error.HTTPError as refused:
        return refused.code, refused.read(), dict(refused.headers)


class FilesCase(StorageCase):
    def setUp(self):
        self.bucket = s3_stand_in.Storage().begin()
        self.addCleanup(self.bucket.end)
        self.storage = dict(STORAGE_ENDPOINT=self.bucket.endpoint, STORAGE_BUCKET=s3_stand_in.BUCKET, STORAGE_REGION=s3_stand_in.REGION,
                            STORAGE_ACCESS_KEY_ID=s3_stand_in.KEY_ID, STORAGE_SECRET_ACCESS_KEY=s3_stand_in.SECRET)
        super().setUp()
        self.of_carl = self.token(self.carl, "openid cloud_storage")

    def ask(self, what: str, status: int = 200, headers=None, **body) -> dict:
        with self.captureOnCommitCallbacks(execute=True):
            answer = self.client.post("/v1/storage/" + what, body, content_type="application/json", headers=self.of_carl if headers is None else headers)
        self.assertEqual(answer.status_code, status, answer.content)
        return answer.json()

    def store(self, path: str, body: bytes = b"hello", headers=None) -> dict:
        link = self.ask("upload", path=path, size=len(body), headers=headers)
        self.assertEqual(follow(link, body)[0], 200)
        return self.ask("finish", upload=link["upload"], headers=headers)["item"]

    def fetch(self, path: str) -> bytes:
        return follow(self.ask("download", path=path))[1]

    def names(self, path: str = "/") -> list[str]:
        return [item["name"] + ("/" if item["folder"] else "") for item in self.ask("list", path=path)["items"]]

    def used(self) -> int:
        return self.client.get("/v1/storage", headers=self.of_carl).json()["used_bytes"]

    def limit(self, size: int) -> None:
        """The free amount in bytes, for this test."""
        original = services.to_bytes
        self.addCleanup(setattr, services, "to_bytes", original)
        services.to_bytes = lambda gigabytes: size


class TransferTests(FilesCase):
    def test_a_file_there_and_back(self):
        link = self.ask("upload", path="/Größe 1.txt", size=5)
        self.assertEqual((link["method"], link["headers"], link["expires_in"]), ("PUT", {"Content-Length": "5", "If-None-Match": "*"}, 900))
        self.assertNotIn("Gr", link["url"])                                      # its name is not in the address
        self.assertNotIn(s3_stand_in.SECRET, str(link))
        self.assertEqual((self.names(), self.used()), ([], 5))                   # not a file yet, and its room is taken
        self.assertEqual(self.ask("finish", 409, upload=link["upload"])["error"], "not_uploaded")
        self.assertEqual(follow(link, b"hello")[0], 200)
        item = self.ask("finish", upload=link["upload"])["item"]
        self.assertEqual((item["name"], item["folder"], item["size"]), ("Größe 1.txt", False, 5))
        self.assertEqual(self.ask("finish", upload=link["upload"])["item"], item)   # the answer was lost: asked again
        self.assertEqual((self.names(), self.used()), (["Größe 1.txt"], 5))
        got = self.ask("download", path="/Größe 1.txt")
        self.assertEqual((got["size"], got["method"], got["headers"]), (5, "GET", {}))
        status, body, headers = follow(got)
        self.assertEqual((status, body, headers["Content-Type"]), (200, b"hello", "application/octet-stream"))
        self.assertEqual(headers["Content-Disposition"], "attachment; filename*=UTF-8''Gr%C3%B6%C3%9Fe%201.txt")

    def test_a_file_keeps_its_own_date(self):
        def stored(modified) -> dt.datetime:
            link = self.ask("upload", path="/a", size=5, modified=modified)
            follow(link, b"hello")
            return dt.datetime.fromisoformat(self.ask("finish", upload=link["upload"])["item"]["modified"])

        self.assertEqual(stored("2019-05-04T12:00:00+02:00"), dt.datetime(2019, 5, 4, 10, tzinfo=dt.timezone.utc))
        self.assertEqual(self.ask("download", path="/a")["modified"], "2019-05-04T10:00:00+00:00")
        for wrong in ("2999-01-01T00:00:00Z", "1969-01-01T00:00:00Z", "0001-01-01T00:00:00+10:00", None):
            self.assertLess(timezone.now() - stored(wrong), dt.timedelta(minutes=1), wrong)
        for wrong in ("yesterday", "2019-05-04T12:00:00", 5, ""):
            self.assertEqual(self.ask("upload", 400, path="/a", size=1, modified=wrong)["error"], "bad_date")

    def test_an_empty_file(self):
        self.store("/empty", b"")
        self.assertEqual((self.fetch("/empty"), self.names()), (b"", ["empty"]))

    def test_a_link_is_for_one_file_of_one_size_and_once(self):
        link = self.ask("upload", path="/a", size=5)
        self.assertEqual(follow(link, b"longer than it was said to be", **{"Content-Length": None})[0], 403)
        self.assertEqual(follow({**link, "url": link["url"].replace("/f/", "/f/x")}, b"hello")[0], 403)
        self.assertEqual(follow({**link, "method": "DELETE"}, b"hello")[0], 403)
        self.assertEqual(follow(link, b"hello", **{"If-None-Match": None})[0], 403)
        self.assertEqual(follow(link, b"hello")[0], 200)
        self.assertEqual(follow(link, b"other")[0], 412)
        self.ask("finish", upload=link["upload"])
        self.assertEqual(self.fetch("/a"), b"hello")

    def test_a_link_runs_out(self):
        bucket = objects.bucket()
        old = bucket.link("PUT", "f/late", 900, headers={"Content-Length": "1"}, when=dt.datetime.now(dt.timezone.utc) - dt.timedelta(seconds=901))
        self.assertEqual(follow({"url": old.url, "method": old.method, "headers": old.headers}, b"x")[0], 403)

    def test_a_storage_that_ignores_the_size_gains_nobody_room(self):
        self.bucket.lax = True
        link = self.ask("upload", path="/a", size=1)
        self.assertEqual(follow(link, b"x" * 5000, **{"Content-Length": None})[0], 200)
        self.assertEqual(self.ask("finish", 409, upload=link["upload"])["error"], "wrong_size")
        self.assertEqual((self.names(), self.used(), self.bucket.kept), ([], 0, {}))

    def test_a_new_file_in_the_place_of_one(self):
        self.store("/a", b"before")
        [old] = self.bucket.kept
        self.assertEqual(self.store("/a", b"after!!")["size"], 7)
        self.assertEqual((self.fetch("/a"), self.names(), self.used()), (b"after!!", ["a"], 7))
        self.assertNotIn(old, self.bucket.kept)

    def test_two_uploads_to_one_place(self):
        first, second = (self.ask("upload", path="/a", size=5) for _ in range(2))
        self.assertEqual(self.used(), 5)                                          # the first's room is free again
        follow(first, b"first"), follow(second, b"2nd!!")
        self.ask("finish", upload=second["upload"])
        self.assertEqual(self.ask("finish", 409, upload=first["upload"])["error"], "upload_ended")
        self.assertEqual(self.fetch("/a"), b"2nd!!")

    def test_cancelled(self):
        link = self.ask("upload", path="/a", size=5)
        follow(link, b"hello")
        self.ask("cancel", upload=link["upload"])
        self.assertEqual((self.used(), self.bucket.kept), (0, {}))
        self.assertEqual(self.ask("finish", 409, upload=link["upload"])["error"], "upload_ended")
        self.store("/a")
        kept = StoredContent.objects.get(state=StoredContent.KEPT)
        self.assertEqual(self.ask("cancel", 409, upload=kept.key)["error"], "finished")

    def test_a_storage_that_does_not_answer(self):
        link = self.ask("upload", path="/a", size=5)
        follow(link, b"hello")
        self.bucket.fails = True
        with self.assertLogs("ultrastore_portal.storage.files", "WARNING"):
            self.assertEqual(self.ask("finish", 502, upload=link["upload"])["error"], "storage_unreachable")
        self.bucket.fails = False
        self.ask("finish", upload=link["upload"])
        with override_settings(STORAGE_ENDPOINT="http://127.0.0.1:9"):            # nobody there at all
            with self.assertLogs("ultrastore_portal.storage.files", "WARNING"):
                self.ask("delete", path="/a")
        self.assertEqual((self.names(), len(self.bucket.kept)), ([], 1))
        files.maintain()
        self.assertEqual(self.bucket.kept, {})


class LimitTests(FilesCase):
    def test_what_does_not_fit_gets_no_link(self):
        self.limit(10)
        self.store("/a", b"123456")
        refused = self.ask("upload", 507, path="/b", size=5)
        self.assertEqual({key: refused[key] for key in ("error", "used_bytes", "limit_bytes", "needed_bytes", "url")},
                         {"error": "storage_full", "used_bytes": 6, "limit_bytes": 10, "needed_bytes": 5, "url": ROOT + "/storage/"})
        self.store("/b", b"1234")
        self.assertEqual(self.used(), 10)
        self.ask("upload", 507, path="/c", size=1)
        self.store("/a", b"654321")                                                # the same room again
        self.ask("delete", path="/b")
        self.store("/c", b"1")

    def test_uploads_on_their_way_count(self):
        self.limit(10)
        self.ask("upload", path="/a", size=6)
        self.ask("upload", 507, path="/b", size=5)
        StoredContent.objects.update(created=timezone.now() - files.UPLOAD_TIME - dt.timedelta(minutes=1))
        self.assertEqual(files.maintain()["ended"], 1)
        self.ask("upload", path="/b", size=5)

    def test_a_limit_that_shrank_deletes_nothing(self):
        self.store("/a", b"123456")
        self.limit(5)
        self.assertEqual(self.fetch("/a"), b"123456")
        self.ask("upload", 507, path="/b", size=1)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/"), "more than the account may keep")
        self.store("/a", b"12345")                                                 # a smaller one is room made
        self.ask("move", **{"from": "/a", "to": "/b"})
        self.assertNotContains(self.client.get("/storage/"), "more than the account may keep")

    def test_paid_for_it_is_larger_at_once(self):
        self.offer(100)
        size = 4 * 1024 * MB
        self.ask("upload", path="/a", size=size)
        self.ask("upload", 507, path="/b", size=size)
        self.bought(100)
        self.ask("upload", path="/b", size=size)

    def test_one_file_has_an_end_too(self):
        self.assertEqual(self.ask("upload", 413, path="/a", size=5 * 1024 ** 3)["most_bytes"], objects.MAX_OBJECT)
        for size in (-1, "5", None, 1.5, True):
            self.assertEqual(self.ask("upload", 400, path="/a", size=size)["error"], "bad_size")

    def test_an_address_that_is_not_confirmed_stores_nothing(self):
        User.objects.filter(pk=self.carl.pk).update(email_verified=False)
        self.assertEqual(self.ask("upload", 403, path="/a", size=1)["error"], "unverified")

    def test_not_every_name_is_one(self):
        for path in ("a", "", None, 5, "/a/../b", "/./a", "/a\\b", "/a\nb", "/a\x00", "/" + "x" * 256, "/x" * 65):
            self.assertIn(self.ask("upload", 400, path=path, size=1)["error"], ("bad_path", "bad_name"), repr(path))
        original, files.MAX_ITEMS = files.MAX_ITEMS, 1
        self.addCleanup(setattr, files, "MAX_ITEMS", original)
        self.store("/a")
        self.ask("upload", 507, path="/b", size=1)
        self.ask("folder", 507, path="/b")
        self.store("/a")


class TreeTests(FilesCase):
    def test_folders(self):
        self.assertTrue(self.ask("folder", path="/Photos")["created"])
        self.assertFalse(self.ask("folder", path="/Photos")["created"])
        self.ask("folder", 404, path="/none/2026")
        self.ask("folder", path="/Photos/2026")
        self.store("/Photos/2026/a.jpg", b"picture")
        self.store("/Photos/A.JPG")
        self.store("/Photos/a.jpg")                                                # case counts
        self.assertEqual((self.names(), self.names("/Photos"), self.names("/Photos/2026/")), (["Photos/"], ["2026/", "A.JPG", "a.jpg"], ["a.jpg"]))
        self.assertEqual(self.names("/Photos/2026/a.jpg"), ["a.jpg"])              # of a file: the file
        self.assertEqual([self.ask("list", path=path)["folder"] for path in ("/", "/Photos", "/Photos/2026/a.jpg")], [True, True, False])
        for what, status, body in (("upload", 409, dict(path="/Photos", size=1)), ("folder", 409, dict(path="/Photos/a.jpg")), ("download", 409, dict(path="/Photos")),
                                   ("download", 409, dict(path="/")), ("download", 404, dict(path="/x")), ("list", 404, dict(path="/x")),
                                   ("upload", 409, dict(path="/Photos/a.jpg/b", size=1)), ("delete", 400, dict(path="/")), ("delete", 404, dict(path="/x"))):
            self.ask(what, status, **body)

    def test_moved_and_renamed(self):
        self.ask("folder", path="/a")
        self.ask("folder", path="/a/b")
        self.store("/a/b/file", b"in it")
        self.store("/other")
        self.ask("move", **{"from": "/a/b", "to": "/c"})
        self.assertEqual((self.fetch("/c/file"), self.names("/a")), (b"in it", []))
        for source, target, status in (("/c", "/c/d", 409), ("/c", "/other", 409), ("/other", "/a", 409), ("/", "/x", 400), ("/x", "/y", 404), ("/other", "/none/y", 404)):
            self.ask("move", status, **{"from": source, "to": target})
        self.ask("move", **{"from": "/other", "to": "/other"})
        self.assertEqual(self.ask("move", **{"from": "/other", "to": "/c/renamed"})["item"]["name"], "renamed")
        self.assertEqual(self.names("/c"), ["file", "renamed"])

    def test_the_same_letter_written_two_ways_is_one_name(self):
        self.store("/Mu\u0308ller", b"one")
        self.assertEqual((self.names(), self.fetch("/M\u00fcller")), (["M\u00fcller"], b"one"))

    def test_a_folder_goes_with_everything_in_it(self):
        self.ask("folder", path="/a")
        self.ask("folder", path="/a/b")
        self.store("/a/one"), self.store("/a/b/two"), self.store("/three")
        pending = self.ask("upload", path="/a/b/four", size=5)
        follow(pending, b"hello")
        self.assertEqual(self.ask("delete", path="/a")["deleted"], 4)
        self.assertEqual((self.names(), len(self.bucket.kept)), (["three"], 2))
        self.assertEqual(self.ask("finish", 409, upload=pending["upload"])["error"], "folder_gone")
        self.assertEqual((self.used(), len(self.bucket.kept)), (5, 1))

    def test_a_long_folder_in_pages(self):
        original, files.PAGE = files.PAGE, 2
        self.addCleanup(setattr, files, "PAGE", original)
        for number in range(5):
            self.ask("folder", path=f"/{number}")
        seen, after = [], None
        while True:
            page = self.ask("list", path="/", **({"after": after} if after else {}))
            seen += [item["name"] for item in page["items"]]
            after = page["next"]
            if after is None:
                break
        self.assertEqual(seen, list("01234"))
        for after in ("x", -1, True, 2 ** 70):
            self.ask("list", 400, path="/", after=after)


class WhoTests(FilesCase):
    def test_an_account_sees_its_own_alone(self):
        self.store("/a")
        [content] = StoredContent.objects.all()
        dora = self.token(User.objects.create_user("dora@example.org", PASSWORD, email_verified=True), "openid cloud_storage")
        self.assertEqual(self.ask("list", headers=dora, path="/")["items"], [])
        self.ask("download", 404, headers=dora, path="/a")
        self.ask("finish", 404, headers=dora, upload=content.key)
        self.ask("cancel", 404, headers=dora, upload=content.key)
        self.store("/a", b"hers", headers=dora)
        self.assertEqual(self.fetch("/a"), b"hello")

    def test_the_right_is_asked_for(self):
        for what in ("list", "folder", "upload", "finish", "cancel", "download", "move", "delete"):
            self.assertEqual(self.ask(what, 401, headers={}, path="/")["error"], "invalid_token")
            # A service the person merely signed in to reads how much there is, and none of it.
            self.assertEqual(self.ask(what, 403, headers=self.token(self.carl), path="/")["error"], "insufficient_scope")
            self.assertEqual(self.client.get("/v1/storage/" + what, headers=self.of_carl).status_code, 405)
        self.assertEqual(self.client.get("/v1/storage", headers=self.token(self.carl)).status_code, 200)
        for body in ("[]", "{", '"x"'):
            answer = self.client.post("/v1/storage/list", body, content_type="application/json", headers=self.of_carl)
            self.assertEqual(answer.json()["error"], "bad_request")

    def test_the_applications_may_ask_for_it(self):
        self.assertIn("cloud_storage", Client.objects.get(client_id="ultraaccount").allowed_scopes())

    def test_without_a_storage(self):
        self.store("/a")
        with override_settings(STORAGE_ENDPOINT=""):
            for what, body in (("upload", dict(path="/b", size=1)), ("finish", dict(upload="x")), ("download", dict(path="/a"))):
                self.assertEqual(self.ask(what, 503, **body)["error"], "not_connected")
            self.assertEqual(files.sweep(), 0)
            with self.assertRaisesMessage(CommandError, "ULTRASTORE_PORTAL_STORAGE_ENDPOINT"):
                call_command("storage", "check")

    def test_too_many_uploads(self):
        from ultrastore_portal.api import storage as api
        original, api.UPLOADS_AN_HOUR = api.UPLOADS_AN_HOUR, 2
        self.addCleanup(setattr, api, "UPLOADS_AN_HOUR", original)
        self.assertEqual([self.client.post("/v1/storage/upload", {"path": "/a", "size": 1}, content_type="application/json", headers=self.of_carl).status_code
                          for _ in range(3)], [200, 200, 429])


class SharedTests(FilesCase):
    """A file for somebody without an account: ChatCube's large files."""

    def setUp(self):
        super().setUp()
        services.set_setting("chatcube_free_mb", "64", self.operator)
        self.ask("folder", path="/ChatCube")
        self.store("/ChatCube/a1b2", b"sealed bytes")

    def share(self, path="/ChatCube/a1b2") -> str:
        return self.ask("share", path=path)["share"]

    def shared(self, word, status: int = 200) -> dict:
        return self.ask("shared", status, headers={}, share=word)

    def test_somebody_without_an_account_fetches_it(self):
        word = self.share()
        self.assertRegex(word, "^[A-Za-z0-9_-]{43}$")
        link = self.shared(word)
        self.assertEqual(link["size"], 12)
        status, body, headers = follow(link)
        self.assertEqual((status, body), (200, b"sealed bytes"))
        # A download, never a page, and its owner's name for it is not said.
        self.assertIn("attachment", headers["Content-Disposition"])
        self.assertNotIn("a1b2", headers["Content-Disposition"])
        self.assertNotIn("a1b2", str(link))
        # A piece of it, for a download that goes on after a break.
        self.assertEqual(follow(link, Range="bytes=7-")[:2], (206, b"bytes"))
        there = SharedFile.objects.get()
        self.assertEqual((there.fetched, str(there)), (1, f"shared file {there.pk}"))
        self.assertIsNotNone(there.last_fetched)

    def test_asked_again_it_has_the_same_word(self):
        self.assertEqual(self.share(), self.share())
        self.ask("move", **{"from": "/ChatCube/a1b2", "to": "/kept"})
        self.assertEqual(follow(self.shared(self.share("/kept")))[1], b"sealed bytes")

    def test_only_its_owner_shares_it(self):
        other = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.ask("share", 404, headers=self.token(other, "openid cloud_storage"), path="/ChatCube/a1b2")
        self.ask("share", 403, headers=self.token(self.carl), path="/ChatCube/a1b2")
        self.ask("share", 401, headers={}, path="/ChatCube/a1b2")
        self.assertEqual(SharedFile.objects.count(), 0)

    def test_no_word_no_file(self):
        self.share()
        for word in ("", "x" * 43, None, 7, ["a"], {"a": 1}, "/ChatCube/a1b2", "a1b2"):
            self.assertEqual(self.shared(word, 404)["error"], "not_found")
        self.assertEqual(self.client.get("/v1/storage/shared").status_code, 405)
        self.assertEqual(self.client.post("/v1/storage/shared", "[]", content_type="application/json").status_code, 400)

    def test_what_is_no_file_is_not_shared(self):
        self.assertEqual(self.ask("share", 409, path="/ChatCube")["error"], "is_a_folder")
        self.assertEqual(self.ask("share", 409, path="/")["error"], "is_a_folder")
        self.ask("share", 404, path="/ChatCube/none")
        self.ask("share", 400, path="ChatCube/a1b2")

    def test_it_ends_with_the_file(self):
        word = self.share()
        self.ask("delete", path="/ChatCube/a1b2")
        self.shared(word, 404)
        self.store("/ChatCube/a1b2", b"another")
        self.shared(word, 404)
        word = self.share()
        self.assertTrue(self.ask("unshare", path="/ChatCube/a1b2")["unshared"])
        self.assertFalse(self.ask("unshare", path="/ChatCube/a1b2")["unshared"])
        self.shared(word, 404)
        self.assertEqual(self.fetch("/ChatCube/a1b2"), b"another")

    def test_a_closed_account_shares_nothing(self):
        word = self.share()
        User.objects.filter(pk=self.carl.pk).update(is_active=False)
        self.assertEqual(self.shared(word, 410)["error"], "account_closed")
        User.objects.filter(pk=self.carl.pk).update(is_active=True)
        self.shared(word)
        with self.captureOnCommitCallbacks(execute=True):
            closure.erase(self.carl)
        self.shared(word, 404)
        self.assertEqual(SharedFile.objects.count(), 0)

    def test_the_operator_says_who_sends_how_much(self):
        mine = lambda: self.client.get("/v1/storage", headers=self.of_carl).json()["chatcube"]["file_bytes"]   # noqa: E731
        self.assertEqual(mine(), 64 * MB)
        # As it is until the operator changes it: paid storage brings it.
        services.set_setting("chatcube_free_mb", "0", self.operator)
        self.assertEqual(mine(), 0)
        refused = self.ask("share", 403, path="/ChatCube/a1b2")
        self.assertEqual((refused["error"], refused["url"]), ("not_in_plan", ROOT + "/storage/"))
        self.offer()
        self.bought()
        self.assertEqual(mine(), 2048 * MB)
        word = self.share()
        plans = self.client.get("/v1/storage/plans").json()["chatcube"]
        self.assertEqual(plans, {"free_file_bytes": 0, "paid_file_bytes": 2048 * MB})
        # What was sent stays fetchable when the plan has ended.
        self.on_day(timezone.localdate() + dt.timedelta(days=90))
        self.assertEqual(mine(), 0)
        self.shared(word)

    def test_a_file_that_is_too_large(self):
        services.set_setting("chatcube_free_mb", "1", self.operator)
        StoredContent.objects.update(size=MB + 16 * 17)   # what sealing a file of 1 MB adds
        self.share()
        self.ask("unshare", path="/ChatCube/a1b2")
        StoredContent.objects.update(size=MB + 200 * 1024)
        refused = self.ask("share", 413, path="/ChatCube/a1b2")
        self.assertEqual((refused["error"], refused["most_bytes"]), ("too_large", MB))

    def test_paying_never_gives_less(self):
        services.set_setting("chatcube_free_mb", "3000", self.operator)
        self.assertEqual(services.paid_chat_file_bytes(), 3000 * MB)
        for wrong in ("", "-1", "2.5", "many", "4097"):
            with self.assertRaises(services.Refused):
                services.set_setting("chatcube_paid_mb", wrong, self.operator)

    def test_too_many_from_one_address(self):
        from ultrastore_portal.api import storage as api
        original, api.FETCHES_AN_HOUR = api.FETCHES_AN_HOUR, 2
        self.addCleanup(setattr, api, "FETCHES_AN_HOUR", original)
        word = self.share()
        self.assertEqual([self.client.post("/v1/storage/shared", {"share": word}, content_type="application/json").status_code for _ in range(3)], [200, 200, 429])

    def test_stopped_by_the_staff(self):
        word = self.share()
        self.sign_in("operator@example.org")
        page = lambda **given: self.client.post("/operator/storage/shared/", given, follow=True)   # noqa: E731
        self.assertContains(page(action="stop", word="nothing", because="malware"), "There is no shared file")
        self.assertContains(page(action="stop", word=word, because=" "), "Say why")
        self.assertContains(page(action="stop", word=f" {word} ", because="malware"), "Stopped: nobody")
        self.assertEqual(self.shared(word, 410)["error"], "stopped")
        # Its account does not get around it.
        self.assertEqual(self.ask("share", 403, path="/ChatCube/a1b2")["error"], "stopped")
        self.assertFalse(self.ask("unshare", path="/ChatCube/a1b2")["unshared"])
        self.shared(word, 410)
        entry = AuditEntry.objects.get(action="storage.stop")
        self.assertEqual((entry.detail["because"], entry.detail["account"]), ("malware", self.carl.pk))
        self.assertNotIn(word, str(entry.detail) + entry.target)
        self.assertContains(page(action="allow", word=word), "can be fetched again")
        self.shared(word)


class PagesTests(FilesCase):
    def test_how_much_is_used_and_no_name_for_the_staff(self):
        self.store("/A private name.txt", b"x" * 3 * MB)
        self.sign_in("carl@example.org")
        self.assertContains(self.client.get("/storage/"), "uses <b>3.0\xa0MB</b> of it")
        self.assertContains(self.client.get("/account/"), "Cloud storage</a>: 3.0\xa0MB of 5 GB")
        self.assertContains(self.client.get("/account/leave/"), "Your files in the cloud storage (3.0\xa0MB) are deleted with the account.")
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/storage/")
        self.assertContains(page, "1 file of 1 account are kept, 3.0\xa0MB in all")
        self.assertNotContains(page, "private")
        self.assertNotIn("private", str(StoredItem.objects.get()))


class CleaningTests(FilesCase):
    def test_the_row_waits_for_its_link_to_run_out(self):
        link = self.ask("upload", path="/a", size=5)
        self.ask("cancel", upload=link["upload"])
        self.assertEqual(follow(link, b"hello")[0], 200)                           # the link was good still
        self.assertEqual(files.maintain(), {"ended": 0, "deleted": 0, "waiting": 1})
        self.assertEqual(self.bucket.kept, {})
        StoredContent.objects.update(link_until=timezone.now() - dt.timedelta(seconds=1))
        self.assertEqual(files.maintain(), {"ended": 0, "deleted": 1, "waiting": 0})

    def test_what_the_storage_keeps_is_asked_for_again(self):
        self.store("/a")
        self.bucket.keeps = set(self.bucket.kept)
        with self.assertLogs("ultrastore_portal.storage.files", "WARNING"):
            self.ask("delete", path="/a")
            StoredContent.objects.update(link_until=timezone.now() - dt.timedelta(seconds=1))
            self.assertEqual(files.maintain()["waiting"], 1)
        self.bucket.keeps = set()
        self.assertEqual((files.maintain()["deleted"], self.bucket.kept), (1, {}))

    def test_an_erased_account_leaves_nothing(self):
        self.ask("folder", path="/a")
        self.store("/a/b"), self.store("/c")
        self.ask("upload", path="/d", size=5)
        closure.request_deletion(self.carl)
        self.assertEqual(self.fetch("/c"), b"hello")                               # until then it is all there
        with self.captureOnCommitCallbacks(execute=True):
            closure.erase(self.carl)
        self.assertEqual((StoredItem.objects.count(), self.bucket.kept), (0, {}))
        self.assertEqual(set(StoredContent.objects.values_list("state", "user", "name")), {("gone", None, "")})

    def test_a_removed_row_of_an_account_leaves_nothing(self):
        dora = User.objects.create_user("dora@example.org", PASSWORD, email_verified=True)
        self.store("/a", headers=self.token(dora, "openid cloud_storage"))
        dora.delete()
        self.assertEqual(len(self.bucket.kept), 1)
        StoredContent.objects.update(link_until=timezone.now() - dt.timedelta(seconds=1))
        files.maintain()
        self.assertEqual((StoredContent.objects.count(), self.bucket.kept), (0, {}))

    def test_the_bucket_beside_the_books(self):
        self.bucket.page = 2
        for name in "abcde":
            self.store("/" + name)
        lost = sorted(self.bucket.kept)[0]
        del self.bucket.kept[lost]
        old = timezone.now() - files.ORPHAN_AGE - dt.timedelta(hours=1)
        for key, when in (("f/old", old), ("f/new", timezone.now()), ("else/old", old)):
            self.bucket.kept[key], self.bucket.dates[key] = b"123", when
        found = files.compare()
        self.assertEqual((found.objects, found.unknown, found.unknown_bytes, found.missing, found.deleted), (6, 1, 3, 1, 0))
        self.assertIn("f/old", self.bucket.kept)                                   # said, not deleted
        said = io.StringIO()
        call_command("storage", "compare", "--delete-unknown", stdout=said)
        self.assertIn("LOST", said.getvalue())
        self.assertIn(": 1 deleted", said.getvalue())
        self.assertEqual({"f/old", "f/new", "else/old"} & set(self.bucket.kept), {"f/new", "else/old"})


class BucketTests(FilesCase):
    def check(self) -> str:
        said = io.StringIO()
        try:
            call_command("storage", "check", stdout=said)
        except CommandError as refused:
            return str(refused)
        return said.getvalue()

    def test_a_bucket_that_does_everything(self):
        self.assertIn("stores, fetches and deletes", self.check())
        self.assertEqual(self.bucket.kept, {})
        said = io.StringIO()
        call_command("storage", "maintain", stdout=said)
        self.assertEqual(said.getvalue(), "0 unfinished upload(s) ended, 0 object(s) deleted, 0 waiting\n")

    def test_what_is_wrong_with_one_is_said(self):
        self.bucket.lax = True
        self.assertIn("works twice", self.check())
        self.assertIn("larger than agreed", self.check())
        self.bucket.lax, self.bucket.open_to_all = False, True
        self.assertIn("OPEN", self.check())
        self.bucket.open_to_all = False
        with override_settings(STORAGE_SECRET_ACCESS_KEY="wrong"):
            self.assertIn("HTTP 403 SignatureDoesNotMatch", self.check())
        with override_settings(STORAGE_BUCKET="another"):
            self.assertIn("HTTP 404 NoSuchBucket", self.check())
        with override_settings(STORAGE_ENDPOINT="http://127.0.0.1:9"):
            self.assertIn("could not be reached", self.check())


class SignatureTests(SimpleTestCase):
    """AWS's published examples of Signature Version 4 for S3 (their documentation, "Examples: Signature Calculations")."""

    class Example(objects.Bucket):
        def _path(self, key):   # theirs name the bucket in the host
            return "/" + key

    bucket = Example("https://examplebucket.s3.amazonaws.com", "", "AKIAIOSFODNN7EXAMPLE", "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", "us-east-1")
    when = dt.datetime(2013, 5, 24, tzinfo=dt.timezone.utc)

    def test_a_link(self):
        self.assertTrue(self.bucket.link("GET", "test.txt", 86400, when=self.when).url.endswith(
            "&X-Amz-Signature=aeeed9bbccd4d02ee5c0109b86d86835f995330da4c265957d157751f604d404"))

    def test_requests(self):
        sent = []
        self.addCleanup(setattr, objects, "call", objects.call)
        objects.call = lambda method, url, headers, body: sent.append(headers["Authorization"][-64:]) or objects.Reply(200)
        self.bucket._ask("GET", "test.txt", when=self.when, range="bytes=0-9")
        self.bucket._ask("GET", "", {"lifecycle": ""}, when=self.when)
        self.bucket._ask("GET", "", {"prefix": "J", "max-keys": "2"}, when=self.when)
        self.assertEqual(sent, ["f0e8bdb87c964420e857bd35b5d6ed310bd44f0170aba48dd91039c6036bdb41",
                                "fea454ca298b7da1c68078a5d1bdbfbbe0d65c699e0f91ac7a200a0136783543",
                                "34b48302e7b5fa45bde8084f4b7868a86f0a534bc59db6670ed5711ef69dc6f7"])
