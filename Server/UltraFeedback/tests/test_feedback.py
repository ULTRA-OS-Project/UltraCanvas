"""The feedback service end to end, through FastAPI's test client, on SQLite
and on whatever ULTRAFEEDBACK_TEST_PG_URL and ULTRAFEEDBACK_TEST_MYSQL_URL
name: the picker's list without the internal tools, an item of each kind
written by a signed-in person, the board read by nobody in particular, what
stays private, the votes, the thread with the team and what counts as
unread, a duplicate merged, the attachments, and the team's changes."""

from __future__ import annotations

import json
import os
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from ultrastore_db.operator_session import issue

from ultrafeedback.account import AccountError, CachedVerifier, Person, shown_name
from ultrafeedback.app import create_app
from ultrafeedback.config import Settings
from ultrafeedback.store import KINDS, STATUSES, seed_products, words_of

STAFF = {"Authorization": "Bearer staff-token"}
ANNA = {"Authorization": "Bearer us_anna"}
BEN = {"Authorization": "Bearer us_ben"}
TABLES = ["people", "replies", "attachments", "seen", "follows", "votes", "entries", "items", "products", "meta"]
PEOPLE = {"us_anna": Person("u-anna", "Anna", "anna@example.org"), "us_ben": Person("u-ben", "Ben", "ben@example.org")}


def verifier(token: str) -> Person:
    if token not in PEOPLE:
        raise AccountError(401, "signed_out", "This machine is signed out: sign in again")
    return PEOPLE[token]


def database_urls() -> list[str]:
    urls = ["sqlite"]
    if os.environ.get("ULTRAFEEDBACK_TEST_PG_URL"):
        urls.append("postgresql")
    if os.environ.get("ULTRAFEEDBACK_TEST_MYSQL_URL"):
        urls.append("mysql")
    return urls


def database_url(kind: str, tmp_path) -> str:
    if kind == "sqlite":
        return "sqlite:///" + str(tmp_path / "feedback.sqlite3")
    url = os.environ["ULTRAFEEDBACK_TEST_PG_URL" if kind == "postgresql" else "ULTRAFEEDBACK_TEST_MYSQL_URL"]
    from ultrastore_db import Database
    db = Database(url)
    db.script([f"DROP TABLE IF EXISTS {t}" for t in TABLES])
    db.close()
    return url


@pytest.fixture(params=database_urls())
def client(request, tmp_path):
    settings = Settings(database=database_url(request.param, tmp_path), staff_token="staff-token", operator_session_secret="shared-secret",
                        attachment_dir=str(tmp_path / "attachments"), max_attachment_mb=1, max_attachments=2, items_per_hour=6)
    sent: list[tuple[str, str, str, str]] = []
    app = create_app(settings, verifier=verifier, mailer=lambda to, subject, text, reply_to="": sent.append((to, subject, text, reply_to)))
    with TestClient(app) as c:
        c.sent = sent   # the mails the service sent
        yield c
    app.state.store.close()


def new_item(client, who=ANNA, **over):
    body = {"kind": "feature", "product": "app.ultramail", "title": "Dark mode for the message list", "body": "The list is bright at night."}
    body.update(over)
    r = client.post("/v1/items", json=body, headers=who)
    assert r.status_code == 200, r.text
    return r.json()


# ----- the products -----
def test_seed_list_is_sound():
    products = seed_products()
    ids = [p["id"] for p in products]
    assert len(ids) == len(set(ids))
    for p in products:
        assert p["id"].startswith("app." if p["kind"] == "app" else "lib."), p
        assert p["name"] and isinstance(p["internal"], bool)
    assert {"app.texter", "app.ultrafeedback", "lib.ultracanvas", "lib.fileloader", "lib.ultraai", "lib.ultranet"} <= set(ids)
    assert next(p for p in products if p["id"] == "lib.ultracanvas")["components"]


def test_picker_has_the_apps_and_libraries_and_no_internal_tool(client):
    r = client.get("/v1/products")
    assert r.status_code == 200
    data = r.json()
    assert data["other"] == "other"
    ids = [p["id"] for p in data["products"]]
    assert "app.texter" in ids and "lib.ultranet" in ids
    for internal in ("app.demoapp", "app.csslayouttests", "app.ultrastoreadmin", "app.ultrafeedbackadmin", "app.ultramessagecli"):
        assert internal not in ids
    kinds = [p["kind"] for p in data["products"]]
    assert kinds == sorted(kinds), "the apps, then the libraries"
    libraries = [p for p in data["products"] if p["kind"] == "library"]
    assert libraries[0]["id"] == "lib.ultracanvas", "the framework leads the libraries"
    assert "internal" not in data["products"][0] and "assignee" not in data["products"][0]
    # The team sees them all.
    everything = client.get("/v1/admin/products", headers=STAFF).json()["products"]
    assert any(p["id"] == "app.demoapp" and p["internal"] for p in everything)


def test_kinds_and_statuses(client):
    data = client.get("/v1/kinds").json()
    assert [k["kind"] for k in data["kinds"]] == list(KINDS)
    assert [k["always_private"] for k in data["kinds"]] == [False, False, False, True]
    assert data["roadmap"] == ["planned", "in_progress", "shipped"]


# ----- writing an item -----
def test_writing_needs_an_account_and_reading_the_board_does_not(client):
    body = {"kind": "feature", "product": "app.texter", "title": "Tabs for open files", "body": ""}
    assert client.post("/v1/items", json=body).status_code == 401
    assert client.post("/v1/items", json=body).json()["error"] == "sign_in_required"
    assert client.post("/v1/items", json=body, headers={"Authorization": "Bearer us_nobody"}).json()["error"] == "signed_out"
    item = new_item(client, product="app.texter", title="Tabs for open files")
    assert item["status"] == "new" and item["votes"] == 1 and item["own"] and item["voted"] and item["following"]
    # Nobody in particular reads the board, the item and the roadmap.
    board = client.get("/v1/items").json()
    assert board["total"] == 1 and board["items"][0]["title"] == "Tabs for open files"
    assert "voted" not in board["items"][0] and board["items"][0]["own"] is False
    assert client.get(f"/v1/items/{item['id']}").status_code == 200
    assert client.get("/v1/roadmap").json() == {"planned": [], "in_progress": [], "shipped": []}
    # But votes, comments and the person's own list are theirs alone.
    assert client.put(f"/v1/items/{item['id']}/vote").status_code == 401
    assert client.post(f"/v1/items/{item['id']}/comments", json={"body": "Yes"}).status_code == 401
    assert client.get("/v1/me/items").status_code == 401


def test_product_rules(client):
    def post(**over):
        body = {"kind": "error", "product": "app.texter", "title": "It closes on opening a file", "body": ""}
        body.update(over)
        return client.post("/v1/items", json=body, headers=ANNA)
    assert post(product="").json()["error"] == "product_required"
    assert post(product="other").json()["error"] == "product_other_required"
    other = post(product="other", product_other="  My own tool ")
    assert other.status_code == 200 and other.json()["product"] == "other" and other.json()["product_other"] == "My own tool"
    assert post(product="app.nothing").json()["error"] == "no_such_product"
    assert post(product="app.demoapp").json()["error"] == "no_such_product", "an internal tool is not offered"
    assert post(product="lib.ultracanvas", component="Nonsense").json()["error"] == "no_such_component"
    framework = post(product="lib.ultracanvas", component="Menus and dialogs", fields={"code": "auto b = CreateButton();", "platform": "Linux, clang 18"})
    assert framework.status_code == 200 and framework.json()["component"] == "Menus and dialogs"
    assert framework.json()["fields"]["code"].startswith("auto b")
    # A proposal and an inquiry may be about nothing that exists yet.
    assert post(kind="proposal", product="", title="A calendar app").status_code == 200
    assert post(kind="nonsense").json()["error"] == "bad_kind"
    assert post(title="ab").json()["error"] == "title_too_short"
    assert post(fields={"Bad Name": "x"}).json()["error"] == "bad_field"
    # Six an hour in this test's settings; three are written.
    assert post(title="A fourth one").status_code == 200
    assert post(title="A fifth one").status_code == 200
    assert post(title="A sixth one").status_code == 200
    assert post(title="A seventh one").json()["error"] == "too_many"


def test_an_inquiry_is_private_and_so_are_the_private_fields(client):
    inquiry = new_item(client, kind="inquiry", product="", title="A plug-in for our CAD format", fields={"budget": "5000 EUR", "contact": "anna@example.org"},
                       private=False)
    assert inquiry["private"] is True
    report = new_item(client, kind="error", product="app.texter", title="Crash on a large file", fields={"steps": "Open a 2 GB log", "system": "Ubuntu 24.04"})
    hidden = new_item(client, kind="error", product="app.ultrapassword", title="The vault opens without the password", private=True)
    # The board: neither the inquiry nor the hidden report.
    assert [i["id"] for i in client.get("/v1/items", params={"sort": "new"}).json()["items"]] == [report["id"]]
    assert client.get("/v1/items", params={"kind": "inquiry"}).json()["total"] == 0
    for who in ({}, BEN):
        assert client.get(f"/v1/items/{inquiry['id']}", headers=who).status_code == 404
        assert client.get(f"/v1/items/{hidden['id']}", headers=who).status_code == 404
        assert client.post(f"/v1/items/{hidden['id']}/comments", json={"body": "?"}, headers=BEN).status_code == 404
        seen = client.get(f"/v1/items/{report['id']}", headers=who).json()
        assert seen["fields"] == {"steps": "Open a 2 GB log"}, "what the machine said about itself is not on the board"
    assert client.get(f"/v1/items/{report['id']}", headers=ANNA).json()["fields"]["system"] == "Ubuntu 24.04"
    mine = client.get("/v1/me/items", headers=ANNA).json()
    assert mine["total"] == 3 and {i["id"] for i in mine["items"]} == {inquiry["id"], report["id"], hidden["id"]}
    assert client.get("/v1/me/items", headers=BEN).json()["total"] == 0
    # The team reads everything.
    assert client.get("/v1/admin/items", headers=STAFF).json()["total"] == 3
    assert client.get(f"/v1/admin/items/{inquiry['id']}", headers=STAFF).json()["fields"]["budget"] == "5000 EUR"
    # And an inquiry cannot be made public.
    r = client.put(f"/v1/admin/items/{inquiry['id']}", json={"private": False}, headers=STAFF)
    assert r.status_code == 200 and r.json()["private"] is True


# ----- the board -----
def test_votes_filters_search_and_similar(client):
    dark = new_item(client)
    tabs = new_item(client, product="app.texter", title="Tabs for open files", body="")
    crash = new_item(client, kind="error", product="app.texter", title="Texter closes when a file opens", body="")
    r = client.put(f"/v1/items/{tabs['id']}/vote", headers=BEN)
    assert r.json() == {"votes": 2, "voted": True}
    assert client.put(f"/v1/items/{tabs['id']}/vote", headers=BEN).json()["votes"] == 2, "a vote is counted once"
    assert [i["id"] for i in client.get("/v1/items").json()["items"]][0] == tabs["id"]
    assert client.get("/v1/items", headers=BEN).json()["items"][0]["voted"] is True
    assert client.delete(f"/v1/items/{tabs['id']}/vote", headers=BEN).json() == {"votes": 1, "voted": False}
    assert [i["id"] for i in client.get("/v1/items", params={"sort": "new"}).json()["items"]] == [crash["id"], tabs["id"], dark["id"]]
    assert client.get("/v1/items", params={"kind": "error"}).json()["total"] == 1
    assert client.get("/v1/items", params={"product": "app.texter"}).json()["total"] == 2
    assert client.get("/v1/items", params={"q": "DARK mode"}).json()["items"][0]["id"] == dark["id"]
    assert client.get("/v1/items", params={"q": "bright"}).json()["total"] == 1, "the text is searched too"
    assert client.get("/v1/items", params={"limit": 1, "offset": 1}).json()["offset"] == 1
    assert client.get("/v1/items", params={"kind": "nonsense"}).status_code == 400
    similar = client.get("/v1/items/similar", params={"title": "dark mode in the list please"}).json()["items"]
    assert [i["id"] for i in similar] == [dark["id"]]
    assert client.get("/v1/items/similar", params={"title": "Something else entirely"}).json()["items"] == []
    assert client.get("/v1/items/similar", params={"title": "dark mode in the list", "kind": "error"}).json()["items"] == []
    assert words_of("The DARK mode, the dark-mode!") == ["the", "dark", "mode"]
    # Following someone else's item puts it on the follower's list.
    assert client.put(f"/v1/items/{dark['id']}/follow", headers=BEN).json() == {"following": True}
    assert [i["id"] for i in client.get("/v1/me/following", headers=BEN).json()["items"]] == [dark["id"]]
    assert client.delete(f"/v1/items/{dark['id']}/follow", headers=BEN).json() == {"following": False}
    assert client.get("/v1/me/following", headers=BEN).json()["items"] == []


# ----- the thread -----
def test_the_thread_with_the_team_and_what_is_unread(client):
    item = new_item(client)
    path = f"/v1/items/{item['id']}"
    assert client.get("/v1/me/items", headers=ANNA).json()["unread"] == 0
    note = client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Ask the mail team", "internal": True}, headers=STAFF)
    assert note.status_code == 200 and note.json()["kind"] == "note"
    assert client.get("/v1/me/items", headers=ANNA).json()["unread"] == 0, "a note for the team is nobody else's news"
    answer = client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Which theme do you use?"}, headers=STAFF)
    assert answer.json()["staff"] is True and answer.json()["kind"] == "comment"
    updated = client.put(f"/v1/admin/items/{item['id']}", json={"status": "planned", "priority": "high", "assignee": "mail", "release_target": "1.4"},
                         headers=STAFF)
    assert updated.status_code == 200 and updated.json()["status"] == "planned" and updated.json()["priority"] == "high"
    mine = client.get("/v1/me/items", headers=ANNA).json()
    assert mine["unread"] == 2 and mine["items"][0]["unread"] == 2, "the answer and the new status"
    seen = client.get(path, headers=ANNA).json()
    assert [e["kind"] for e in seen["entries"]] == ["comment", "status"], "no note"
    assert seen["entries"][1]["body"] == "planned" and seen["release_target"] == "1.4" and "priority" not in seen and "assignee" not in seen
    assert [e["kind"] for e in client.get(f"/v1/admin/items/{item['id']}", headers=STAFF).json()["entries"]] == ["note", "comment", "status"]
    assert client.post(f"{path}/seen", headers=ANNA).json() == {"unread": 0}
    assert client.get("/v1/me/items", headers=ANNA).json()["unread"] == 0
    reply = client.post(f"{path}/comments", json={"body": "The dark one"}, headers=ANNA)
    assert reply.status_code == 200 and reply.json()["staff"] is False
    assert client.post(f"{path}/comments", json={"body": "Same here"}, headers=BEN).status_code == 200
    assert client.get("/v1/me/items", headers=ANNA).json()["unread"] == 1, "Ben's comment, not her own"
    public = client.get(path).json()
    assert public["comments"] == 3 and [e["body"] for e in public["entries"]] == ["Which theme do you use?", "planned", "The dark one", "Same here"]
    assert client.get("/v1/roadmap").json()["planned"][0]["id"] == item["id"]
    assert client.get("/v1/items", params={"status": "open"}).json()["total"] == 1
    client.put(f"/v1/admin/items/{item['id']}", json={"status": "shipped"}, headers=STAFF)
    assert client.get("/v1/items", params={"status": "open"}).json()["total"] == 0
    assert client.get("/v1/roadmap").json()["shipped"][0]["id"] == item["id"]


def test_the_team_changes_an_item(client):
    item = new_item(client)
    path = f"/v1/admin/items/{item['id']}"
    assert client.get(path).status_code == 401
    assert client.put(path, json={"status": "quoted"}, headers=STAFF).json()["error"] == "bad_status", "a feature is never quoted"
    assert client.put(path, json={"priority": "soon"}, headers=STAFF).json()["error"] == "bad_priority"
    client.put(path, json={"status": "under_review"}, headers=STAFF)
    # A wish that is really an inquiry: the status starts over and it leaves the board.
    moved = client.put(path, json={"kind": "inquiry"}, headers=STAFF).json()
    assert moved["kind"] == "inquiry" and moved["status"] == "new" and moved["private"] is True
    assert client.get("/v1/items").json()["total"] == 0
    back = client.put(path, json={"kind": "error", "private": False, "product": "lib.ultracanvas", "component": "Rendering and drawing"}, headers=STAFF).json()
    assert back["kind"] == "error" and back["private"] is False and back["component"] == "Rendering and drawing"
    assert client.put(path, json={"product": "app.demoapp"}, headers=STAFF).json()["product"] == "app.demoapp", "the team files against an internal tool"
    assert client.put(path, json={"product": "other"}, headers=STAFF).status_code == 400
    assert client.put(path, json={"product": "other", "product_other": "The website"}, headers=STAFF).json()["product_other"] == "The website"
    # The roles: an auditor reads, a support operator writes, a stranger's session is nothing.
    auditor = {"Authorization": "Bearer " + issue("shared-secret", operator_id="op-1", name="Ada", role="auditor")}
    support = {"Authorization": "Bearer " + issue("shared-secret", operator_id="op-2", name="Sam", role="support")}
    forged = {"Authorization": "Bearer " + issue("another-secret", operator_id="op-3", name="Eve", role="admin")}
    assert client.get("/v1/admin/me", headers=auditor).json()["role"] == "auditor"
    assert client.get(path, headers=auditor).status_code == 200
    assert client.put(path, json={"priority": "low"}, headers=auditor).status_code == 403
    assert client.post(f"{path}/comments", json={"body": "Hello"}, headers=auditor).status_code == 403
    said = client.post(f"{path}/comments", json={"body": "Hello"}, headers=support).json()
    assert said["author_name"] == "Sam"
    assert client.get(path, headers=forged).status_code == 401
    assert client.get("/v1/admin/items", headers=ANNA).status_code == 401, "a person's session is not the team's"
    stats = client.get("/v1/admin/stats", headers=STAFF).json()
    assert stats["items"] == 1 and stats["by_kind"] == {"error": 1}
    assert stats["open"] == 1 and stats["open_by_kind"] == {"error": 1} and stats["new_week"] == 1
    assert stats["by_product"][0]["open"] == 1
    assert stats["unassigned"] == (0 if client.get("/v1/admin/items", headers=STAFF).json()["items"][0]["assignee"] else 1)


def test_a_duplicate_is_merged(client):
    first = new_item(client)
    second = new_item(client, who=BEN, title="Night colours in the message list")
    client.put(f"/v1/items/{second['id']}/vote", headers=ANNA)
    merged = client.post(f"/v1/admin/items/{second['id']}/merge", json={"into": first["id"]}, headers=STAFF)
    assert merged.status_code == 200 and merged.json()["id"] == first["id"] and merged.json()["votes"] == 2, "Anna once, Ben once"
    gone = client.get(f"/v1/items/{second['id']}").json()
    assert gone["status"] == "duplicate" and gone["duplicate_of"] == first["id"]
    assert first["id"] in [i["id"] for i in client.get("/v1/me/following", headers=BEN).json()["items"]]
    assert client.post(f"/v1/admin/items/{first['id']}/merge", json={"into": second["id"]}, headers=STAFF).json()["error"] == "bad_merge"
    assert client.post(f"/v1/admin/items/{first['id']}/merge", json={"into": first["id"]}, headers=STAFF).json()["error"] == "bad_merge"
    assert [i["id"] for i in client.get("/v1/items/similar", params={"title": "Night colours in the message list"}).json()["items"]] == [first["id"]], "never the duplicate"


def test_the_team_edits_the_products(client):
    path = "/v1/admin/products/app.ultracalendar"
    body = {"name": "UltraCalendar", "kind": "app", "description": "Calendar", "assignee": "pim"}
    assert client.put(path, json=body).status_code == 401
    assert client.put("/v1/admin/products/Calendar", json=body, headers=STAFF).json()["error"] == "bad_id"
    assert client.put("/v1/admin/products/lib.ultracalendar", json=body, headers=STAFF).json()["error"] == "bad_kind"
    assert client.put(path, json=body, headers=STAFF).json()["name"] == "UltraCalendar"
    assert "app.ultracalendar" in [p["id"] for p in client.get("/v1/products").json()["products"]]
    item = new_item(client, product="app.ultracalendar", title="Week numbers")
    assert client.get(f"/v1/admin/items/{item['id']}", headers=STAFF).json()["assignee"] == "pim", "a product's owner gets its items"
    # Retired: off the picker, still on the item.
    client.put(path, json={**body, "retired": True}, headers=STAFF)
    assert "app.ultracalendar" not in [p["id"] for p in client.get("/v1/products").json()["products"]]
    assert client.get(f"/v1/items/{item['id']}").json()["product"] == "app.ultracalendar"
    assert client.post("/v1/items", json={"kind": "feature", "product": "app.ultracalendar", "title": "Month view"}, headers=ANNA).status_code == 400


# ----- attachments -----
def test_attachments_are_for_the_author_and_the_team(client, tmp_path):
    item = new_item(client, kind="error", product="app.texter", title="The toolbar overlaps the text")
    path = f"/v1/items/{item['id']}/attachments"
    png = b"\x89PNG\r\n\x1a\n" + b"x" * 64
    assert client.post(path, params={"name": "shot.png"}, content=png).status_code == 401
    assert client.post(path, params={"name": "shot.png"}, content=png, headers=BEN).json()["error"] == "not_yours"
    assert client.post(path, params={"name": ""}, content=png, headers=ANNA).json()["error"] == "name_required"
    assert client.post(path, params={"name": "empty.txt"}, content=b"", headers=ANNA).json()["error"] == "empty"
    assert client.post(path, params={"name": "big.bin"}, content=b"x" * (1024 * 1024 + 1), headers=ANNA).status_code == 413
    sent = client.post(path, params={"name": "../../etc/sh\"ot.png"}, content=png, headers=ANNA)
    assert sent.status_code == 200 and sent.json()["name"] == "sh_ot.png" and sent.json()["size"] == len(png) and sent.json()["media_type"] == "image/png"
    stored = [p for p in Path(tmp_path / "attachments").rglob("*") if p.is_file()]
    assert len(stored) == 1 and stored[0].name == sent.json()["sha256"]
    listed = client.get(f"/v1/items/{item['id']}").json()["attachments"]
    assert listed == [{"id": sent.json()["id"], "name": "sh_ot.png", "size": len(png), "media_type": "image/png", "readable": False}]
    assert client.get(f"/v1/items/{item['id']}", headers=ANNA).json()["attachments"][0]["readable"] is True
    one = f"{path}/{sent.json()['id']}"
    assert client.get(one).status_code == 401
    assert client.get(one, headers=BEN).status_code == 403
    mine = client.get(one, headers=ANNA)
    assert mine.status_code == 200 and mine.content == png and mine.headers["content-type"] == "application/octet-stream"
    assert "attachment" in mine.headers["content-disposition"] and mine.headers["x-content-type-options"] == "nosniff"
    assert client.get(one, headers=STAFF).content == png
    other = new_item(client, kind="error", product="app.texter", title="Another report altogether")
    assert client.get(f"/v1/items/{other['id']}/attachments/{sent.json()['id']}", headers=ANNA).status_code == 404
    assert client.post(path, params={"name": "log.txt"}, content=b"line", headers=ANNA).status_code == 200
    assert client.post(path, params={"name": "third.txt"}, content=b"line", headers=ANNA).json()["error"] == "too_many_attachments"


# ----- the account -----
def test_the_verifier_is_cached_and_names_are_never_the_email():
    calls: list[str] = []

    def verify(token: str) -> Person:
        calls.append(token)
        return verifier(token)

    cached = CachedVerifier(verify, seconds=60)
    assert cached("us_anna").name == "Anna" and cached("us_anna").id == "u-anna"
    assert calls == ["us_anna"]
    with pytest.raises(AccountError):
        cached("us_nobody")
    with pytest.raises(AccountError):
        cached("us_nobody")
    assert calls == ["us_anna", "us_nobody", "us_nobody"], "a refusal is asked again"
    assert shown_name({"sub": "u-12ab", "name": "", "email": "x@example.org"}) == "User 12AB"
    assert shown_name({"sub": "u-1", "name": " Ada "}) == "Ada"


def test_the_account_is_asked_with_the_token(monkeypatch):
    import io
    import urllib.error
    import urllib.request

    from ultrafeedback.account import account_service_verifier

    answers = {"good": {"sub": "p-7", "name": "Ada", "email": "ada@example.org", "email_verified": True},
               "unverified": {"sub": "p-8", "name": "Bo", "email": "bo@example.org", "email_verified": False}}

    def urlopen(request, timeout=0):
        assert request.full_url == "https://account.example/oauth/userinfo"
        token = request.get_header("Authorization").removeprefix("Bearer ")
        if token not in answers:
            raise urllib.error.HTTPError(request.full_url, 401, "Unauthorized", {}, io.BytesIO(b'{"error": "invalid_token"}'))
        return io.BytesIO(json.dumps(answers[token]).encode())

    monkeypatch.setattr(urllib.request, "urlopen", urlopen)
    verify = account_service_verifier("https://account.example/")
    assert verify("good") == Person(id="p-7", name="Ada", email="ada@example.org")
    with pytest.raises(AccountError) as refused:
        verify("stale")
    assert (refused.value.status, refused.value.code) == (401, "invalid_token")
    with pytest.raises(AccountError) as unverified:
        verify("unverified")
    assert unverified.value.code == "email_not_verified"


def test_statuses_cover_every_kind():
    assert set(STATUSES) == set(KINDS)
    for statuses in STATUSES.values():
        assert statuses[0] == "new" and len(statuses) == len(set(statuses))
    assert json.dumps(STATUSES)


def test_standard_replies(client):
    replies = client.get("/v1/admin/replies", headers=STAFF).json()["replies"]
    by_id = {r["id"]: r for r in replies}
    assert {"accepted", "bug-verified", "feature-considered", "question", "forwarded", "rejected"} <= set(by_id)
    assert by_id["bug-verified"]["status"] == "confirmed" and by_id["bug-verified"]["kinds"] == ["error"]
    assert client.get("/v1/admin/replies", headers=ANNA).status_code == 401

    # A standard reply sent: the answer and the status in one call, both read by the sender.
    item = new_item(client, kind="error")
    sent = client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": by_id["bug-verified"]["body"], "status": "confirmed"}, headers=STAFF)
    assert sent.status_code == 200
    seen = client.get(f"/v1/items/{item['id']}", headers=ANNA).json()
    assert seen["status"] == "confirmed"
    assert [e["kind"] for e in seen["entries"]] == ["comment", "status"] and seen["entries"][0]["body"].startswith("Thanks for your feedback entry")
    assert client.get("/v1/me/items", headers=ANNA).json()["unread"] == 2, "the answer and the new status"
    bad = client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "x", "status": "quoted"}, headers=STAFF)
    assert bad.status_code == 400 and bad.json()["error"] == "bad_status"
    for status in ("accepted", "clarifying", "forwarded", "declined"):
        assert client.put(f"/v1/admin/items/{item['id']}", json={"status": status}, headers=STAFF).json()["status"] == status

    # The team's own: changed, added, removed - and a removed one does not come back.
    changed = client.put("/v1/admin/replies/accepted", json={"title": "Accepted", "body": "Got it, thanks.", "status": "accepted"}, headers=STAFF)
    assert changed.json()["body"] == "Got it, thanks."
    added = client.put("/v1/admin/replies/needs-log", json={"title": "Needs a log", "body": "Please attach the log.", "status": "clarifying",
                                                              "kinds": ["error"]}, headers=STAFF)
    assert added.status_code == 200 and added.json()["kinds"] == ["error"]
    assert client.get("/v1/admin/replies", headers=STAFF).json()["replies"][-1]["id"] == "needs-log"
    wrong = client.put("/v1/admin/replies/quote", json={"title": "Quote", "body": "x", "status": "quoted", "kinds": ["error"]}, headers=STAFF)
    assert wrong.status_code == 400 and wrong.json()["error"] == "bad_status"
    assert client.put("/v1/admin/replies/Bad Id", json={"title": "x", "body": "x"}, headers=STAFF).status_code == 400
    assert client.delete("/v1/admin/replies/rejected", headers=STAFF).status_code == 200
    assert "rejected" not in {r["id"] for r in client.get("/v1/admin/replies", headers=STAFF).json()["replies"]}


def test_replies_in_the_senders_language(client):
    # The app says which language it speaks; only the team reads it.
    item = new_item(client, kind="error", title="Die Liste bleibt leer", language="de_AT")
    assert "language" not in client.get(f"/v1/items/{item['id']}", headers=BEN).json()
    assert client.get(f"/v1/admin/items/{item['id']}", headers=STAFF).json()["language"] == "de-AT"
    odd = new_item(client, kind="error", title="No language worth the name", language="<b>")
    assert client.get(f"/v1/admin/items/{odd['id']}", headers=STAFF).json()["language"] == ""

    # The seeded replies come in every language the applications speak.
    by_id = {r["id"]: r for r in client.get("/v1/admin/replies", headers=STAFF).json()["replies"]}
    assert by_id["bug-verified"]["texts"]["de"].startswith("Vielen Dank") and len(by_id["bug-verified"]["texts"]) == 30

    # A save without texts keeps them; one with texts sets them, an empty one dropped.
    kept = client.put("/v1/admin/replies/accepted", json={"title": "Accepted", "body": "Got it, thanks."}, headers=STAFF).json()
    assert kept["texts"] == by_id["accepted"]["texts"]
    put = client.put("/v1/admin/replies/accepted", json={"title": "Accepted", "body": "Got it, thanks.",
                                                           "texts": {"fr": " Bien reçu, merci. ", "de": "", "en": "ignored"}}, headers=STAFF).json()
    assert put["texts"] == {"fr": "Bien reçu, merci."}
    bad = client.put("/v1/admin/replies/accepted", json={"title": "Accepted", "body": "x", "texts": {"not a tag": "x"}}, headers=STAFF)
    assert bad.status_code == 400 and bad.json()["error"] == "bad_language"


def test_the_answer_is_mailed_to_the_sender(client):
    item = new_item(client, kind="error", title="Die Liste\nbleibt leer", language="de")
    assert client.get("/v1/me", headers=ANNA).json()["mail"] is True
    note = client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Looks like the cache.", "internal": True}, headers=STAFF)
    assert note.status_code == 200 and client.sent == [], "a note for the team is no mail"
    client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Wir sehen es uns an.", "status": "accepted"}, headers=STAFF)
    (to, subject, text, reply_to), = client.sent
    assert to == "anna@example.org" and reply_to == ""
    assert subject == f"[UltraFeedback #{item['id']}] Die Liste bleibt leer", "one line, whatever the title holds"
    assert text.startswith("Das ULTRA-OS-Team") and "Wir sehen es uns an." in text

    # Turned off by the person: the answer waits in the app alone.
    assert client.put("/v1/me/settings", json={"mail": False}, headers=ANNA).json()["mail"] is False
    client.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Noch etwas."}, headers=STAFF)
    assert len(client.sent) == 1 and client.get("/v1/me", headers=ANNA).json()["mail"] is False
    assert client.put("/v1/me/settings", json={"mail": True}).status_code == 401


def test_an_item_forwarded_by_email(client):
    item = new_item(client, kind="inquiry", title="A plug-in for our CAD format", fields={"budget": "5000"})
    path = f"/v1/admin/items/{item['id']}/forward"
    assert client.post(path, json={"to": "sales@example.org"}, headers=ANNA).status_code == 401
    assert client.post(path, json={"to": "not an address"}, headers=STAFF).json()["error"] == "bad_address"
    done = client.post(path, json={"to": "sales@example.org", "note": "One for you."}, headers=STAFF)
    assert done.status_code == 200 and done.json()["status"] == "forwarded"
    (to, subject, text, reply_to), = client.sent
    assert to == "sales@example.org" and reply_to == "anna@example.org", "the colleague's answer goes to the sender"
    assert "One for you." in text and "5000" in text and "A plug-in for our CAD format" in subject
    seen = client.get(f"/v1/items/{item['id']}", headers=ANNA).json()
    assert [e["kind"] for e in seen["entries"]] == ["status"], "where it went is the team's note, not the sender's"
    notes = [e for e in client.get(f"/v1/admin/items/{item['id']}", headers=STAFF).json()["entries"] if e["kind"] == "note"]
    assert "sales@example.org" in notes[0]["body"]


def test_no_mail_server_no_mail(tmp_path):
    app = create_app(Settings(database="sqlite:///" + str(tmp_path / "f.sqlite3"), staff_token="staff-token"), verifier=verifier)
    with TestClient(app) as c:
        item = new_item(c)
        assert c.post(f"/v1/admin/items/{item['id']}/comments", json={"body": "Thanks."}, headers=STAFF).status_code == 200
        assert c.post(f"/v1/admin/items/{item['id']}/forward", json={"to": "a@example.org"}, headers=STAFF).json()["error"] == "no_mail"
    app.state.store.close()
