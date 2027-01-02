"""The feedback board end to end, through its JSON service under /feedback/:
the picker's list without the internal tools, an item of each kind written
by a signed-in account, the board read by nobody in particular, what stays
private, the votes, the thread with the team and what counts as unread, a
duplicate merged, the attachments, the team's changes, the mail, and what
is left of a person's words when the account is erased."""

from __future__ import annotations

import json
import shutil
import tempfile
from importlib import import_module
from pathlib import Path
from types import SimpleNamespace

from django.apps import apps
from django.contrib.auth import get_user_model
from django.core import mail
from django.db import connection
from django.test import TestCase, override_settings
from django.utils import timezone

from ultrastore_portal.accounts import closure
from ultrastore_portal.feedback import services
from ultrastore_portal.feedback.constants import KINDS, STATUSES, seed_products
from ultrastore_portal.feedback.models import Item, Preference, Product
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client, Grant

User = get_user_model()
STAFF = {"Authorization": "Bearer staff-token"}
NOBODY: dict = {}


class Service(TestCase):
    """Two accounts and the calls of the service (test_help.py builds on it as well)."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        override = override_settings(FEEDBACK_DIR=self.folder / "feedback", FEEDBACK_STAFF_TOKEN="staff-token",
                                     FEEDBACK_MAX_ATTACHMENT_MB=1, FEEDBACK_MAX_ATTACHMENTS=2,
                                     FEEDBACK_ITEMS_PER_HOUR=6)
        override.enable()
        self.addCleanup(override.disable)
        self.anna_account = User.objects.create_user("anna@example.org", "a password of hers", name="Anna", email_verified=True)
        self.ben_account = User.objects.create_user("ben@example.org", "a password of his", name="Ben", email_verified=True)
        self.anna, self.ben = self.signed_in(self.anna_account), self.signed_in(self.ben_account)

    # -- helpers ---------------------------------------------------------
    def signed_in(self, user) -> dict:
        """The header of an application that signed this account in."""
        grant = Grant.objects.create(user=user, client=Client.objects.get(client_id="ultraaccount"), scope="openid profile email",
                                     auth_time=timezone.now())
        return {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}

    def operator(self, user, password: str) -> dict:
        """The header of UltraAdminSupport after this operator signed in at the portal."""
        answer = self.client.post("/v1/operators/signin", json.dumps({"email": user.email, "password": password}), content_type="application/json")
        self.assertEqual(answer.status_code, 200, answer.content)
        return {"Authorization": "Bearer " + answer.json()["token"]}

    def get(self, path: str, who: dict = NOBODY, **query):
        return self.client.get("/feedback" + path, query, headers=who)

    def send(self, method: str, path: str, body: dict | None = None, who: dict = NOBODY):
        """A request that writes, with the mails it leads to sent."""
        with self.captureOnCommitCallbacks(execute=True):
            return getattr(self.client, method)("/feedback" + path, json.dumps(body or {}), content_type="application/json", headers=who)

    def post(self, path: str, body: dict | None = None, who: dict = NOBODY):
        return self.send("post", path, body, who)

    def put(self, path: str, body: dict | None = None, who: dict = NOBODY):
        return self.send("put", path, body, who)

    def delete(self, path: str, who: dict = NOBODY):
        return self.send("delete", path, None, who)

    def upload(self, item_id: int, name: str, data: bytes, who: dict = NOBODY):
        return self.client.post(f"/feedback/v1/items/{item_id}/attachments", data, content_type="application/octet-stream",
                                query_params={"name": name}, headers=who)

    def new_item(self, who: dict | None = None, **over) -> dict:
        body = {"kind": "feature", "product": "app.ultramail", "title": "Dark mode for the message list", "body": "The list is bright at night."}
        body.update(over)
        response = self.post("/v1/items", body, who or self.anna)
        self.assertEqual(response.status_code, 200, response.content)
        return response.json()

    def refused(self, response, status: int, code: str):
        self.assertEqual((response.status_code, response.json().get("error")), (status, code), response.content)


class FeedbackCase(Service):
    # -- the products ------------------------------------------------------
    def test_seed_list_is_sound(self):
        products = seed_products()
        ids = [p["id"] for p in products]
        self.assertEqual(len(ids), len(set(ids)))
        for p in products:
            self.assertTrue(p["id"].startswith("app." if p["kind"] == "app" else "lib."), p)
            self.assertTrue(p["name"] and isinstance(p["internal"], bool))
        self.assertLessEqual({"app.texter", "app.ultrafeedback", "lib.ultracanvas", "lib.fileloader", "lib.ultraai", "lib.ultranet"}, set(ids))
        self.assertTrue(next(p for p in products if p["id"] == "lib.ultracanvas")["components"])

    def test_picker_has_the_apps_and_libraries_and_no_internal_tool(self):
        response = self.get("/v1/products")
        self.assertEqual(response.status_code, 200)
        self.assertEqual(response["Access-Control-Allow-Origin"], "*")
        data = response.json()
        self.assertEqual(data["other"], "other")
        ids = [p["id"] for p in data["products"]]
        self.assertIn("app.texter", ids)
        self.assertIn("lib.ultranet", ids)
        for internal in ("app.demoapp", "app.csslayouttests", "app.ultrastoreadmin", "app.ultraadminsupport", "app.ultramessagecli"):
            self.assertNotIn(internal, ids)
        kinds = [p["kind"] for p in data["products"]]
        self.assertEqual(kinds, sorted(kinds), "the apps, then the libraries")
        libraries = [p for p in data["products"] if p["kind"] == "library"]
        self.assertEqual(libraries[0]["id"], "lib.ultracanvas", "the framework leads the libraries")
        self.assertNotIn("internal", data["products"][0])
        self.assertNotIn("assignee", data["products"][0])
        # The team sees them all.
        everything = self.get("/v1/admin/products", STAFF).json()["products"]
        self.assertTrue(any(p["id"] == "app.demoapp" and p["internal"] for p in everything))

    def test_the_list_follows_the_code_and_keeps_what_the_team_set(self):
        self.put("/v1/admin/products/app.texter", {"name": "Texter, renamed", "kind": "app", "assignee": "tom"}, STAFF)
        self.delete("/v1/admin/replies/rejected", STAFF)
        services.Product.objects.filter(product_id="lib.ultranet").delete()
        services.seed()   # the next start of the service
        everything = {p["id"]: p for p in self.get("/v1/admin/products", STAFF).json()["products"]}
        self.assertEqual(everything["app.texter"]["name"], "Texter, renamed")
        self.assertIn("lib.ultranet", everything, "a product the database lacks is added")
        self.assertNotIn("rejected", {r["id"] for r in self.get("/v1/admin/replies", STAFF).json()["replies"]}, "a removed reply stays removed")

    def test_kinds_and_statuses(self):
        data = self.get("/v1/kinds").json()
        self.assertEqual([k["kind"] for k in data["kinds"]], list(KINDS[:4]), "an application from before Help does not hear of it (test_help.py)")
        self.assertEqual([k["always_private"] for k in data["kinds"]], [False, False, False, True])
        self.assertEqual(data["roadmap"], ["planned", "in_progress", "shipped"])
        self.assertEqual(set(STATUSES), set(KINDS))
        for statuses in STATUSES.values():
            self.assertEqual(statuses[0], "new")
            self.assertEqual(len(statuses), len(set(statuses)))
        self.assertEqual(self.client.get("/feedback/healthz").content, b"ok")

    # -- writing an item ---------------------------------------------------
    def test_writing_needs_an_account_and_reading_the_board_does_not(self):
        body = {"kind": "feature", "product": "app.texter", "title": "Tabs for open files", "body": ""}
        self.refused(self.post("/v1/items", body), 401, "sign_in_required")
        stale = self.post("/v1/items", body, {"Authorization": "Bearer nobodys-token"})
        self.refused(stale, 401, "invalid_token")
        self.assertIn("invalid_token", stale["WWW-Authenticate"])
        item = self.new_item(product="app.texter", title="Tabs for open files")
        self.assertEqual((item["status"], item["votes"], item["own"], item["voted"], item["following"]), ("new", 1, True, True, True))
        self.assertEqual(item["author_name"], "Anna")
        # Nobody in particular reads the board, the item and the roadmap.
        board = self.get("/v1/items").json()
        self.assertEqual((board["total"], board["items"][0]["title"]), (1, "Tabs for open files"))
        self.assertNotIn("voted", board["items"][0])
        self.assertIs(board["items"][0]["own"], False)
        self.assertEqual(self.get(f"/v1/items/{item['id']}").status_code, 200)
        self.assertEqual(self.get("/v1/roadmap").json(), {"planned": [], "in_progress": [], "shipped": []})
        # But votes, comments and the person's own list are theirs alone.
        self.assertEqual(self.put(f"/v1/items/{item['id']}/vote").status_code, 401)
        self.assertEqual(self.post(f"/v1/items/{item['id']}/comments", {"body": "Yes"}).status_code, 401)
        self.assertEqual(self.get("/v1/me/items").status_code, 401)
        # An address answers the methods it has, and a body is a JSON object.
        self.refused(self.delete("/v1/items", self.anna), 405, "method_not_allowed")
        with self.captureOnCommitCallbacks(execute=True):
            broken = self.client.post("/feedback/v1/items", "not json", content_type="application/json", headers=self.anna)
        self.refused(broken, 400, "bad_request")
        self.refused(self.post("/v1/items", {**body, "title": 7}, self.anna), 400, "bad_request")

    def test_a_token_that_is_over_and_an_account_that_is_closed_write_nothing(self):
        Grant.objects.filter(user=self.ben_account).update(revoked=timezone.now())
        self.refused(self.get("/v1/me", self.ben), 401, "invalid_token")
        closure.close(self.anna_account)
        self.refused(self.get("/v1/me", self.anna), 401, "invalid_token")

    def test_a_name_is_never_the_email(self):
        nameless = User.objects.create_user("carla.secret@example.org", "a password of hers", email_verified=True)
        shown = self.get("/v1/me", self.signed_in(nameless)).json()["name"]
        self.assertRegex(shown, r"^User [0-9A-F]{4}$")
        self.assertEqual(self.get("/v1/me", self.anna).json(), {"id": str(self.anna_account.pk), "name": "Anna", "mail": True})

    def test_product_rules(self):
        def post(**over):
            body = {"kind": "error", "product": "app.texter", "title": "It closes on opening a file", "body": ""}
            body.update(over)
            return self.post("/v1/items", body, self.anna)
        self.refused(post(product=""), 400, "product_required")
        self.refused(post(product="other"), 400, "product_other_required")
        other = post(product="other", product_other="  My own tool ")
        self.assertEqual((other.status_code, other.json()["product"], other.json()["product_other"]), (200, "other", "My own tool"))
        self.refused(post(product="app.nothing"), 400, "no_such_product")
        self.refused(post(product="app.demoapp"), 400, "no_such_product")   # an internal tool is not offered
        self.refused(post(product="lib.ultracanvas", component="Nonsense"), 400, "no_such_component")
        framework = post(product="lib.ultracanvas", component="Menus and dialogs", fields={"code": "auto b = CreateButton();", "platform": "Linux, clang 18"})
        self.assertEqual((framework.status_code, framework.json()["component"]), (200, "Menus and dialogs"))
        self.assertTrue(framework.json()["fields"]["code"].startswith("auto b"))
        # A proposal and an inquiry may be about nothing that exists yet.
        self.assertEqual(post(kind="proposal", product="", title="A calendar app").status_code, 200)
        self.refused(post(kind="nonsense"), 400, "bad_kind")
        self.refused(post(title="ab"), 400, "title_too_short")
        self.refused(post(fields={"Bad Name": "x"}), 400, "bad_field")
        # Six an hour in this test's settings; three are written.
        for title in ("A fourth one", "A fifth one", "A sixth one"):
            self.assertEqual(post(title=title).status_code, 200)
        self.refused(post(title="A seventh one"), 429, "too_many")

    def test_an_inquiry_is_private_and_so_are_the_private_fields(self):
        inquiry = self.new_item(kind="inquiry", product="", title="A plug-in for our CAD format",
                                fields={"budget": "5000 EUR", "contact": "anna@example.org"}, private=False)
        self.assertIs(inquiry["private"], True)
        report = self.new_item(kind="error", product="app.texter", title="Crash on a large file",
                               fields={"steps": "Open a 2 GB log", "system": "Ubuntu 24.04"})
        hidden = self.new_item(kind="error", product="app.ultrapassword", title="The vault opens without the password", private=True)
        # The board: neither the inquiry nor the hidden report.
        self.assertEqual([i["id"] for i in self.get("/v1/items", sort="new").json()["items"]], [report["id"]])
        self.assertEqual(self.get("/v1/items", kind="inquiry").json()["total"], 0)
        for who in (NOBODY, self.ben):
            self.assertEqual(self.get(f"/v1/items/{inquiry['id']}", who).status_code, 404)
            self.assertEqual(self.get(f"/v1/items/{hidden['id']}", who).status_code, 404)
            self.assertEqual(self.post(f"/v1/items/{hidden['id']}/comments", {"body": "?"}, self.ben).status_code, 404)
            seen = self.get(f"/v1/items/{report['id']}", who).json()
            self.assertEqual(seen["fields"], {"steps": "Open a 2 GB log"}, "what the machine said about itself is not on the board")
        self.assertEqual(self.get(f"/v1/items/{report['id']}", self.anna).json()["fields"]["system"], "Ubuntu 24.04")
        mine = self.get("/v1/me/items", self.anna).json()
        self.assertEqual((mine["total"], {i["id"] for i in mine["items"]}), (3, {inquiry["id"], report["id"], hidden["id"]}))
        self.assertEqual(self.get("/v1/me/items", self.ben).json()["total"], 0)
        # The team reads everything.
        self.assertEqual(self.get("/v1/admin/items", STAFF).json()["total"], 3)
        self.assertEqual(self.get(f"/v1/admin/items/{inquiry['id']}", STAFF).json()["fields"]["budget"], "5000 EUR")
        # And an inquiry cannot be made public.
        response = self.put(f"/v1/admin/items/{inquiry['id']}", {"private": False}, STAFF)
        self.assertEqual((response.status_code, response.json()["private"]), (200, True))

    # -- the board ---------------------------------------------------------
    def test_votes_filters_search_and_similar(self):
        dark = self.new_item()
        tabs = self.new_item(product="app.texter", title="Tabs for open files", body="")
        crash = self.new_item(kind="error", product="app.texter", title="Texter closes when a file opens", body="")
        self.assertEqual(self.put(f"/v1/items/{tabs['id']}/vote", who=self.ben).json(), {"votes": 2, "voted": True})
        self.assertEqual(self.put(f"/v1/items/{tabs['id']}/vote", who=self.ben).json()["votes"], 2, "a vote is counted once")
        self.assertEqual(self.get("/v1/items").json()["items"][0]["id"], tabs["id"])
        self.assertIs(self.get("/v1/items", self.ben).json()["items"][0]["voted"], True)
        self.assertEqual(self.delete(f"/v1/items/{tabs['id']}/vote", self.ben).json(), {"votes": 1, "voted": False})
        self.assertEqual([i["id"] for i in self.get("/v1/items", sort="new").json()["items"]], [crash["id"], tabs["id"], dark["id"]])
        self.assertEqual(self.get("/v1/items", kind="error").json()["total"], 1)
        self.assertEqual(self.get("/v1/items", product="app.texter").json()["total"], 2)
        self.assertEqual(self.get("/v1/items", q="DARK mode").json()["items"][0]["id"], dark["id"])
        self.assertEqual(self.get("/v1/items", q="bright").json()["total"], 1, "the text is searched too")
        self.assertEqual(self.get("/v1/items", limit=1, offset=1).json()["offset"], 1)
        self.assertEqual(len(self.get("/v1/items", limit=1, offset=1).json()["items"]), 1)
        self.refused(self.get("/v1/items", kind="nonsense"), 400, "bad_kind")
        self.refused(self.get("/v1/items", limit="many"), 400, "bad_request")
        similar = self.get("/v1/items/similar", title="dark mode in the list please").json()["items"]
        self.assertEqual([i["id"] for i in similar], [dark["id"]])
        self.assertEqual(self.get("/v1/items/similar", title="Something else entirely").json()["items"], [])
        self.assertEqual(self.get("/v1/items/similar", title="dark mode in the list", kind="error").json()["items"], [])
        self.assertEqual(services.words_of("The DARK mode, the dark-mode!"), ["the", "dark", "mode"])
        # Following someone else's item puts it on the follower's list.
        self.assertEqual(self.put(f"/v1/items/{dark['id']}/follow", who=self.ben).json(), {"following": True})
        self.assertEqual([i["id"] for i in self.get("/v1/me/following", self.ben).json()["items"]], [dark["id"]])
        self.assertEqual(self.delete(f"/v1/items/{dark['id']}/follow", self.ben).json(), {"following": False})
        self.assertEqual(self.get("/v1/me/following", self.ben).json()["items"], [])

    # -- the thread --------------------------------------------------------
    def test_who_has_an_item(self):
        """Taken by two at once, the second one is told; and the list of what
        is mine or nobody's is the service's, not what a page leaves over."""
        ids = [self.new_item()["id"] for _ in range(3)]
        take = lambda item, body: self.put(f"/v1/admin/items/{item}", body, STAFF)   # noqa: E731
        self.assertEqual(take(ids[0], {"assignee": "Dana", "assignee_was": ""}).json()["assignee"], "Dana")
        late = take(ids[0], {"assignee": "Tom", "assignee_was": "", "priority": "high"})
        self.assertEqual((late.status_code, late.json()["error"]), (409, "assigned_meanwhile"))
        self.assertEqual(self.get(f"/v1/admin/items/{ids[0]}", STAFF).json()["priority"], "", "nothing of it is kept")
        self.assertEqual(take(ids[0], {"assignee": "Tom", "assignee_was": "Dana"}).json()["assignee"], "Tom", "read before, it is no mistake")
        take(ids[1], {"assignee": "Dana"})
        found = lambda **query: sorted(i["id"] for i in self.get("/v1/admin/items", STAFF, **query).json()["items"])   # noqa: E731
        self.assertEqual(found(assignee="Dana", or_nobody="1"), ids[1:])
        self.assertEqual(found(assignee="Dana"), [ids[1]])

    def test_the_team_searches_the_whole_conversation(self):
        item, other = self.new_item(), self.new_item(title="Print on both sides", body="My printer can, the app cannot.")
        team_path = f"/v1/admin/items/{item['id']}"
        self.post(f"{team_path}/comments", {"body": "Is it the same in a VM?"}, STAFF)
        self.post(f"{team_path}/comments", {"body": "Ask the toolkit people", "internal": True}, STAFF)
        self.put(team_path, {"status": "planned"}, STAFF)
        found = lambda q, who, path: [i["id"] for i in self.get(path, who, q=q).json()["items"]]   # noqa: E731
        team, board = "/v1/admin/items", "/v1/items"
        self.assertEqual(found("toolkit", STAFF, team), [item["id"]], "the team's notes too")
        self.assertEqual(found("toolkit", self.anna, board), [], "which nobody else finds")
        self.assertEqual(found("bright night", STAFF, team), [item["id"]])
        self.assertEqual(found("planned", STAFF, team), [], "a change of status is no word of anybody's")
        self.assertEqual(found("VM", STAFF, team), [item["id"]], "a short word alone is looked for too")
        self.assertEqual(found("zz", self.anna, board), [], "and is not left out")
        self.assertEqual(found(" ", STAFF, team), [other["id"], item["id"]])

    def test_the_retired_admin_application_is_offered_no_more(self):
        services.put_product("app.ultrafeedbackadmin", name="UltraFeedback Admin", kind="app", internal=True)
        retire = import_module("ultrastore_portal.feedback.migrations.0003_retire_feedback_admin").retire
        retire(apps, SimpleNamespace(connection=connection))
        self.assertEqual(list(Product.objects.filter(retired=True).values_list("product_id", flat=True)), ["app.ultrafeedbackadmin"])

    def test_the_thread_with_the_team_and_what_is_unread(self):
        item = self.new_item()
        path, team_path = f"/v1/items/{item['id']}", f"/v1/admin/items/{item['id']}"
        self.assertEqual(self.get("/v1/me/items", self.anna).json()["unread"], 0)
        note = self.post(f"{team_path}/comments", {"body": "Ask the mail team", "internal": True}, STAFF)
        self.assertEqual((note.status_code, note.json()["kind"]), (200, "note"))
        self.assertEqual(self.get("/v1/me/items", self.anna).json()["unread"], 0, "a note for the team is nobody else's news")
        answer = self.post(f"{team_path}/comments", {"body": "Which theme do you use?"}, STAFF).json()
        self.assertEqual((answer["staff"], answer["kind"]), (True, "comment"))
        updated = self.put(team_path, {"status": "planned", "priority": "high", "assignee": "mail", "release_target": "1.4"}, STAFF)
        self.assertEqual((updated.status_code, updated.json()["status"], updated.json()["priority"]), (200, "planned", "high"))
        mine = self.get("/v1/me/items", self.anna).json()
        self.assertEqual((mine["unread"], mine["items"][0]["unread"]), (2, 2), "the answer and the new status")
        seen = self.get(path, self.anna).json()
        self.assertEqual([e["kind"] for e in seen["entries"]], ["comment", "status"], "no note")
        self.assertEqual((seen["entries"][1]["body"], seen["release_target"], seen["unread"]), ("planned", "1.4", 2))
        self.assertNotIn("priority", seen)
        self.assertNotIn("assignee", seen)
        self.assertEqual([e["kind"] for e in self.get(team_path, STAFF).json()["entries"]], ["note", "comment", "status"])
        self.assertEqual(self.post(f"{path}/seen", who=self.anna).json(), {"unread": 0})
        self.assertEqual(self.get("/v1/me/items", self.anna).json()["unread"], 0)
        reply = self.post(f"{path}/comments", {"body": "The dark one"}, self.anna)
        self.assertEqual((reply.status_code, reply.json()["staff"]), (200, False))
        self.assertEqual(self.post(f"{path}/comments", {"body": "Same here"}, self.ben).status_code, 200)
        self.assertEqual(self.get("/v1/me/items", self.anna).json()["unread"], 1, "Ben's comment, not her own")
        public = self.get(path).json()
        self.assertEqual(public["comments"], 3)
        self.assertEqual([e["body"] for e in public["entries"]], ["Which theme do you use?", "planned", "The dark one", "Same here"])
        self.assertEqual([e["own"] for e in self.get(path, self.anna).json()["entries"]], [False, False, True, False])
        self.assertEqual(self.get("/v1/roadmap").json()["planned"][0]["id"], item["id"])
        self.assertEqual(self.get("/v1/items", status="open").json()["total"], 1)
        self.put(team_path, {"status": "shipped"}, STAFF)
        self.assertEqual(self.get("/v1/items", status="open").json()["total"], 0)
        self.assertEqual(self.get("/v1/roadmap").json()["shipped"][0]["id"], item["id"])

    def test_the_team_changes_an_item(self):
        item = self.new_item()
        path = f"/v1/admin/items/{item['id']}"
        self.assertEqual(self.get(path).status_code, 401)
        self.refused(self.put(path, {"status": "quoted"}, STAFF), 400, "bad_status")   # a feature is never quoted
        self.refused(self.put(path, {"priority": "soon"}, STAFF), 400, "bad_priority")
        self.put(path, {"status": "under_review"}, STAFF)
        # A wish that is really an inquiry: the status starts over and it leaves the board.
        moved = self.put(path, {"kind": "inquiry"}, STAFF).json()
        self.assertEqual((moved["kind"], moved["status"], moved["private"]), ("inquiry", "new", True))
        self.assertEqual(self.get("/v1/items").json()["total"], 0)
        back = self.put(path, {"kind": "error", "private": False, "product": "lib.ultracanvas", "component": "Rendering and drawing"}, STAFF).json()
        self.assertEqual((back["kind"], back["private"], back["component"]), ("error", False, "Rendering and drawing"))
        self.assertEqual(self.put(path, {"product": "app.demoapp"}, STAFF).json()["product"], "app.demoapp", "the team files against an internal tool")
        self.assertEqual(self.put(path, {"product": "other"}, STAFF).status_code, 400)
        self.assertEqual(self.put(path, {"product": "other", "product_other": "The website"}, STAFF).json()["product_other"], "The website")
        # The roles: an auditor reads, a support operator writes; the sign-in is the portal's.
        ada = User.objects.create_user("ada@example.org", "a password of ada's", name="Ada", email_verified=True, is_staff=True, operator_roles=["auditor"])
        sam = User.objects.create_user("sam@example.org", "a password of sam's", name="Sam", email_verified=True, is_staff=True, operator_roles=["support"])
        auditor, support = self.operator(ada, "a password of ada's"), self.operator(sam, "a password of sam's")
        self.assertEqual(self.get("/v1/admin/me", auditor).json(), {"id": str(ada.pk), "name": "Ada", "role": "auditor", "permissions": sorted(ada.permissions), "mailboxes": []})
        self.assertEqual(self.get(path, auditor).status_code, 200)
        self.assertEqual(self.put(path, {"priority": "low"}, auditor).status_code, 403)
        self.assertEqual(self.post(f"{path}/comments", {"body": "Hello"}, auditor).status_code, 403)
        self.assertEqual(self.post(f"{path}/comments", {"body": "Hello"}, support).json()["author_name"], "Sam")
        self.assertEqual(self.get(path, {"Authorization": "Bearer made-up"}).status_code, 401)
        self.assertEqual(self.get("/v1/admin/items", self.anna).status_code, 401, "a person's session is not the team's")
        # An operator without a name answers as the team, never as an address; one who is no operator any more is nobody.
        sam.name = ""
        sam.save(update_fields=["name"])
        self.assertEqual(self.get("/v1/admin/me", support).json()["name"], "The ULTRA OS team")
        User.objects.filter(pk=sam.pk).update(is_staff=False)
        self.assertEqual(self.get(path, support).status_code, 401)
        self.assertEqual(self.client.post("/v1/operators/signout", headers=auditor).json(), {"signed_out": True})
        self.assertEqual(self.get(path, auditor).status_code, 401)
        with override_settings(FEEDBACK_STAFF_TOKEN=""):
            self.assertEqual(self.get("/v1/admin/me", {"Authorization": "Bearer "}).status_code, 401, "no token set: only an operator is the team")
            self.assertEqual(self.get("/v1/admin/me", STAFF).status_code, 401)
        stats = self.get("/v1/admin/stats", STAFF).json()
        self.assertEqual((stats["items"], stats["by_kind"], stats["open"], stats["open_by_kind"], stats["new_week"]), (1, {"error": 1}, 1, {"error": 1}, 1))
        self.assertEqual(stats["by_product"], [{"product": "other", "open": 1}])
        self.assertEqual(stats["unassigned"], 0 if self.get("/v1/admin/items", STAFF).json()["items"][0]["assignee"] else 1)

    def test_a_duplicate_is_merged(self):
        first = self.new_item()
        second = self.new_item(who=self.ben, title="Night colours in the message list")
        self.put(f"/v1/items/{second['id']}/vote", who=self.anna)
        merged = self.post(f"/v1/admin/items/{second['id']}/merge", {"into": first["id"]}, STAFF)
        self.assertEqual((merged.status_code, merged.json()["id"], merged.json()["votes"]), (200, first["id"], 2), "Anna once, Ben once")
        gone = self.get(f"/v1/items/{second['id']}").json()
        self.assertEqual((gone["status"], gone["duplicate_of"]), ("duplicate", first["id"]))
        self.assertIn(first["id"], [i["id"] for i in self.get("/v1/me/following", self.ben).json()["items"]])
        self.refused(self.post(f"/v1/admin/items/{first['id']}/merge", {"into": second["id"]}, STAFF), 400, "bad_merge")
        self.refused(self.post(f"/v1/admin/items/{first['id']}/merge", {"into": first["id"]}, STAFF), 400, "bad_merge")
        self.refused(self.post(f"/v1/admin/items/{first['id']}/merge", {}, STAFF), 400, "bad_request")
        similar = self.get("/v1/items/similar", title="Night colours in the message list").json()["items"]
        self.assertEqual([i["id"] for i in similar], [first["id"]], "never the duplicate")

    def test_the_team_edits_the_products(self):
        path = "/v1/admin/products/app.ultracalendar"
        body = {"name": "UltraCalendar", "kind": "app", "description": "Calendar", "assignee": "pim"}
        self.assertEqual(self.put(path, body).status_code, 401)
        self.refused(self.put("/v1/admin/products/Calendar", body, STAFF), 400, "bad_id")
        self.refused(self.put("/v1/admin/products/lib.ultracalendar", body, STAFF), 400, "bad_kind")
        self.assertEqual(self.put(path, body, STAFF).json()["name"], "UltraCalendar")
        self.assertIn("app.ultracalendar", [p["id"] for p in self.get("/v1/products").json()["products"]])
        item = self.new_item(product="app.ultracalendar", title="Week numbers")
        self.assertEqual(self.get(f"/v1/admin/items/{item['id']}", STAFF).json()["assignee"], "pim", "a product's owner gets its items")
        # Retired: off the picker, still on the item.
        self.put(path, {**body, "retired": True}, STAFF)
        self.assertNotIn("app.ultracalendar", [p["id"] for p in self.get("/v1/products").json()["products"]])
        self.assertEqual(self.get(f"/v1/items/{item['id']}").json()["product"], "app.ultracalendar")
        self.assertEqual(self.post("/v1/items", {"kind": "feature", "product": "app.ultracalendar", "title": "Month view"}, self.anna).status_code, 400)

    # -- attachments -------------------------------------------------------
    def test_attachments_are_for_the_author_and_the_team(self):
        item = self.new_item(kind="error", product="app.texter", title="The toolbar overlaps the text")
        png = b"\x89PNG\r\n\x1a\n" + b"x" * 64
        self.assertEqual(self.upload(item["id"], "shot.png", png).status_code, 401)
        self.refused(self.upload(item["id"], "shot.png", png, self.ben), 403, "not_yours")
        self.refused(self.upload(item["id"], "", png, self.anna), 400, "name_required")
        self.refused(self.upload(item["id"], "empty.txt", b"", self.anna), 400, "empty")
        self.refused(self.upload(item["id"], "big.bin", b"x" * (1024 * 1024 + 1), self.anna), 413, "too_large")
        sent = self.upload(item["id"], "../../etc/sh\"ot.png", png, self.anna)
        self.assertEqual(sent.status_code, 200, sent.content)
        self.assertEqual((sent.json()["name"], sent.json()["size"], sent.json()["media_type"]), ("sh_ot.png", len(png), "image/png"))
        stored = [p for p in (self.folder / "feedback").rglob("*") if p.is_file()]
        self.assertEqual([p.name for p in stored], [sent.json()["sha256"]])
        listed = self.get(f"/v1/items/{item['id']}").json()["attachments"]
        self.assertEqual(listed, [{"id": sent.json()["id"], "name": "sh_ot.png", "size": len(png), "media_type": "image/png", "readable": False}])
        self.assertIs(self.get(f"/v1/items/{item['id']}", self.anna).json()["attachments"][0]["readable"], True)
        one = f"/v1/items/{item['id']}/attachments/{sent.json()['id']}"
        self.assertEqual(self.get(one).status_code, 401)
        self.assertEqual(self.get(one, self.ben).status_code, 403)
        mine = self.get(one, self.anna)
        self.assertEqual((mine.status_code, b"".join(mine.streaming_content), mine["Content-Type"]), (200, png, "application/octet-stream"))
        self.assertIn("attachment", mine["Content-Disposition"])
        self.assertEqual(mine["X-Content-Type-Options"], "nosniff")
        self.assertEqual(b"".join(self.get(one, STAFF).streaming_content), png)
        other = self.new_item(kind="error", product="app.texter", title="Another report altogether")
        self.assertEqual(self.get(f"/v1/items/{other['id']}/attachments/{sent.json()['id']}", self.anna).status_code, 404)
        self.assertEqual(self.upload(item["id"], "log.txt", b"line", self.anna).status_code, 200)
        self.refused(self.upload(item["id"], "third.txt", b"line", self.anna), 400, "too_many_attachments")

    # -- the standard replies ------------------------------------------------
    def test_standard_replies(self):
        replies = self.get("/v1/admin/replies", STAFF).json()["replies"]
        by_id = {r["id"]: r for r in replies}
        self.assertLessEqual({"accepted", "bug-verified", "feature-considered", "question", "forwarded", "rejected"}, set(by_id))
        self.assertEqual((by_id["bug-verified"]["status"], by_id["bug-verified"]["kinds"]), ("confirmed", ["error"]))
        self.assertEqual(self.get("/v1/admin/replies", self.anna).status_code, 401)

        # A standard reply sent: the answer and the status in one call, both read by the sender.
        item = self.new_item(kind="error")
        sent = self.post(f"/v1/admin/items/{item['id']}/comments", {"body": by_id["bug-verified"]["body"], "status": "confirmed"}, STAFF)
        self.assertEqual(sent.status_code, 200)
        seen = self.get(f"/v1/items/{item['id']}", self.anna).json()
        self.assertEqual(seen["status"], "confirmed")
        self.assertEqual([e["kind"] for e in seen["entries"]], ["comment", "status"])
        self.assertTrue(seen["entries"][0]["body"].startswith("Thanks for your feedback entry"))
        self.assertEqual(self.get("/v1/me/items", self.anna).json()["unread"], 2, "the answer and the new status")
        self.refused(self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "x", "status": "quoted"}, STAFF), 400, "bad_status")
        for status in ("accepted", "clarifying", "forwarded", "declined"):
            self.assertEqual(self.put(f"/v1/admin/items/{item['id']}", {"status": status}, STAFF).json()["status"], status)

        # The team's own: changed, added, removed.
        changed = self.put("/v1/admin/replies/accepted", {"title": "Accepted", "body": "Got it, thanks.", "status": "accepted"}, STAFF)
        self.assertEqual(changed.json()["body"], "Got it, thanks.")
        added = self.put("/v1/admin/replies/needs-log", {"title": "Needs a log", "body": "Please attach the log.", "status": "clarifying",
                                                         "kinds": ["error"]}, STAFF)
        self.assertEqual((added.status_code, added.json()["kinds"]), (200, ["error"]))
        self.assertEqual(self.get("/v1/admin/replies", STAFF).json()["replies"][-1]["id"], "needs-log")
        self.refused(self.put("/v1/admin/replies/quote", {"title": "Quote", "body": "x", "status": "quoted", "kinds": ["error"]}, STAFF), 400, "bad_status")
        self.refused(self.put("/v1/admin/replies/quote", {"title": "Quote", "body": "x", "kinds": ["nonsense"]}, STAFF), 400, "bad_kind")
        self.assertEqual(self.put("/v1/admin/replies/Bad Id", {"title": "x", "body": "x"}, STAFF).status_code, 400)
        self.assertEqual(self.delete("/v1/admin/replies/rejected", STAFF).status_code, 200)
        self.assertNotIn("rejected", {r["id"] for r in self.get("/v1/admin/replies", STAFF).json()["replies"]})

    def test_replies_in_the_senders_language(self):
        # The app says which language it speaks; only the team reads it.
        item = self.new_item(kind="error", title="Die Liste bleibt leer", language="de_AT")
        self.assertNotIn("language", self.get(f"/v1/items/{item['id']}", self.ben).json())
        self.assertEqual(self.get(f"/v1/admin/items/{item['id']}", STAFF).json()["language"], "de-AT")
        odd = self.new_item(kind="error", title="No language worth the name", language="<b>")
        self.assertEqual(self.get(f"/v1/admin/items/{odd['id']}", STAFF).json()["language"], "")

        # The seeded replies come in every language the applications speak.
        by_id = {r["id"]: r for r in self.get("/v1/admin/replies", STAFF).json()["replies"]}
        self.assertTrue(by_id["bug-verified"]["texts"]["de"].startswith("Vielen Dank"))
        self.assertEqual(len(by_id["bug-verified"]["texts"]), 30)

        # A save without texts keeps them; one with texts sets them, an empty one dropped.
        kept = self.put("/v1/admin/replies/accepted", {"title": "Accepted", "body": "Got it, thanks."}, STAFF).json()
        self.assertEqual(kept["texts"], by_id["accepted"]["texts"])
        put = self.put("/v1/admin/replies/accepted", {"title": "Accepted", "body": "Got it, thanks.",
                                                      "texts": {"fr": " Bien reçu, merci. ", "de": "", "en": "ignored"}}, STAFF).json()
        self.assertEqual(put["texts"], {"fr": "Bien reçu, merci."})
        self.refused(self.put("/v1/admin/replies/accepted", {"title": "Accepted", "body": "x", "texts": {"not a tag": "x"}}, STAFF), 400, "bad_language")

    # -- the mail ----------------------------------------------------------
    def test_the_answer_is_mailed_to_the_sender(self):
        item = self.new_item(kind="error", title="Die Liste\nbleibt leer", language="de")
        self.assertIs(self.get("/v1/me", self.anna).json()["mail"], True)
        note = self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Looks like the cache.", "internal": True}, STAFF)
        self.assertEqual((note.status_code, mail.outbox), (200, []), "a note for the team is no mail")
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Wir sehen es uns an.", "status": "accepted"}, STAFF)
        sent, = mail.outbox
        self.assertEqual((sent.to, sent.reply_to), (["anna@example.org"], []))
        self.assertEqual(sent.subject, f"[UltraFeedback #{item['id']}] Die Liste bleibt leer", "one line, whatever the title holds")
        self.assertTrue(sent.body.startswith("Das ULTRA-OS-Team"))
        self.assertIn("Wir sehen es uns an.", sent.body)

        # The address is the account's, as it is when the answer is written.
        self.anna_account.email = "anna@example.net"
        self.anna_account.save(update_fields=["email"])
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Noch eine Frage."}, STAFF)
        self.assertEqual(mail.outbox[-1].to, ["anna@example.net"])

        # Turned off by the person: the answer waits in the app alone.
        self.assertIs(self.put("/v1/me/settings", {"mail": False}, self.anna).json()["mail"], False)
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Noch etwas."}, STAFF)
        self.assertEqual(len(mail.outbox), 2)
        self.assertIs(self.get("/v1/me", self.anna).json()["mail"], False)
        self.assertEqual(self.put("/v1/me/settings", {"mail": True}).status_code, 401)
        self.refused(self.put("/v1/me/settings", {"mail": "yes"}, self.anna), 400, "bad_request")

    def test_an_item_forwarded_by_email(self):
        item = self.new_item(kind="inquiry", title="A plug-in for our CAD format", fields={"budget": "5000"})
        path = f"/v1/admin/items/{item['id']}/forward"
        self.assertEqual(self.post(path, {"to": "sales@example.org"}, self.anna).status_code, 401)
        self.refused(self.post(path, {"to": "not an address"}, STAFF), 400, "bad_address")
        done = self.post(path, {"to": "sales@example.org", "note": "One for you."}, STAFF)
        self.assertEqual((done.status_code, done.json()["status"]), (200, "forwarded"))
        sent, = mail.outbox
        self.assertEqual((sent.to, sent.reply_to), (["sales@example.org"], ["anna@example.org"]), "the colleague's answer goes to the sender")
        self.assertIn("One for you.", sent.body)
        self.assertIn("5000", sent.body)
        self.assertIn("A plug-in for our CAD format", sent.subject)
        seen = self.get(f"/v1/items/{item['id']}", self.anna).json()
        self.assertEqual([e["kind"] for e in seen["entries"]], ["status"], "where it went is the team's note, not the sender's")
        notes = [e for e in self.get(f"/v1/admin/items/{item['id']}", STAFF).json()["entries"] if e["kind"] == "note"]
        self.assertIn("sales@example.org", notes[0]["body"])

    @override_settings(EMAIL_BACKEND="django.core.mail.backends.console.EmailBackend")
    def test_no_mail_server_no_mail(self):
        item = self.new_item()
        self.assertEqual(self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Thanks."}, STAFF).status_code, 200)
        self.refused(self.post(f"/v1/admin/items/{item['id']}/forward", {"to": "a@example.org"}, STAFF), 503, "no_mail")
        self.assertEqual(self.get(f"/v1/admin/items/{item['id']}", STAFF).json()["status"], "new", "nothing left the machine: not forwarded")

    # -- leaving -----------------------------------------------------------
    def test_an_erased_account_leaves_its_words_without_its_name(self):
        item = self.new_item(kind="error", product="app.texter", title="Crash on a large file",
                             fields={"steps": "Open a 2 GB log", "contact": "anna@example.org"})
        other = self.new_item(who=self.ben, title="Night colours in the message list")
        self.post(f"/v1/items/{other['id']}/comments", {"body": "Yes please"}, self.anna)
        self.put("/v1/me/settings", {"mail": False}, self.anna)
        closure.erase(self.anna_account)
        seen = self.get(f"/v1/admin/items/{item['id']}", STAFF).json()
        self.assertEqual((seen["author_name"], seen["fields"], seen["title"]), ("Former user", {"steps": "Open a 2 GB log"}, "Crash on a large file"))
        self.assertEqual(self.get(f"/v1/items/{other['id']}").json()["entries"][0]["author_name"], "Former user")
        self.assertFalse(Preference.objects.filter(user=self.anna_account).exists())
        self.assertEqual(Item.objects.get(pk=item["id"]).author_id, self.anna_account.pk, "the row still names the account's id")
        # The team's answer goes nowhere, and a forward says there is nobody to answer.
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Fixed."}, STAFF)
        self.assertEqual(mail.outbox, [])
        self.post(f"/v1/admin/items/{item['id']}/forward", {"to": "dev@example.org"}, STAFF)
        self.assertEqual(mail.outbox[-1].reply_to, [])
        self.assertIn("account is gone", mail.outbox[-1].body)
