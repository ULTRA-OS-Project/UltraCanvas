"""The feedback records, on the service's database (ultrastore_db: MySQL or
PostgreSQL in production, SQLite for tests and development only).

The products a report can be about (every ULTRA OS app, the framework and
each library; an internal tool is flagged and offered to nobody outside),
the items - an error report, a feature wish, a proposal for an app or a
service, a programming inquiry - with their thread (the comments, the
team's internal notes, every status change as an entry of its own), the
votes, who follows what, when each person last read an item, and the
attachments' records (the bytes are files in the attachment folder).

Version: 0.1.0
"""

from __future__ import annotations

import json
import time
from importlib import resources
from typing import Any

from ultrastore_db import Database

SCHEMA = 1

KINDS = ("error", "feature", "proposal", "inquiry")
# What an item can be, per kind, in the order a person meets them.
STATUSES: dict[str, tuple[str, ...]] = {
    "error": ("new", "accepted", "clarifying", "confirmed", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "feature": ("new", "accepted", "clarifying", "under_review", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "proposal": ("new", "accepted", "clarifying", "under_review", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "inquiry": ("new", "clarifying", "quoted", "accepted", "in_work", "delivered", "declined", "forwarded"),
}
# What the people read for them: accepted "Accepted", clarifying
# "Questioned" (the team asked the sender something), confirmed "Verified",
# declined "Rejected", forwarded "Forwarded to email" (the conversation goes
# on by email with whoever is in charge).
ROADMAP_STATUSES = ("planned", "in_progress", "shipped")
CLOSED_STATUSES = ("shipped", "declined", "duplicate", "delivered")
PRIORITIES = ("", "low", "normal", "high", "urgent")
PRODUCT_KINDS = ("app", "library")
OTHER_PRODUCT = "other"
# The fields of a form only the author and the team read, whatever the
# item's visibility: what the machine reported about itself, a log, how to
# reach the person, what they would pay.
PRIVATE_FIELDS = frozenset({"system", "output", "contact", "budget"})
MAX_FIELDS = 24
MAX_FIELD_CHARS = 20000


def now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def iso_before(seconds: int) -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(time.time() - seconds))


def _json(text: str | None, default: Any) -> Any:
    try:
        return json.loads(text) if text else default
    except ValueError:
        return default


# The standard replies the service starts with: a text the team sends with
# one click, and the status the item takes with it. `kinds` empty: every
# kind. {name} is the sender's name, {title} the item's, {product} what it is
# about. `body` is the English text; `texts` the same in other languages, by
# language tag - the team's app fills in the one in the sender's language.
# The team changes, adds and removes them in UltraFeedback Admin.
SEED_REPLIES: tuple[dict, ...] = (
    {"id": "accepted", "title": "Accepted", "status": "accepted", "kinds": [],
     "body": "Thanks for your feedback entry. We have accepted it and will look into it."},
    {"id": "bug-verified", "title": "Bug verified", "status": "confirmed", "kinds": ["error"],
     "body": "Thanks for your feedback entry. We could reproduce the problem and will inform you when the bug is fixed."},
    {"id": "feature-considered", "title": "Feature will be considered", "status": "under_review", "kinds": ["feature"],
     "body": "Thanks for your feedback entry. We will consider your feature request to be implemented in the near future."},
    {"id": "proposal-considered", "title": "Proposal will be considered", "status": "under_review", "kinds": ["proposal"],
     "body": "Thanks for your proposal. We will consider it when we plan the next apps and services, and tell you what we decide."},
    {"id": "question", "title": "Question to the sender", "status": "clarifying", "kinds": [],
     "body": "Thanks for your feedback entry. To go on with it we need a little more from you: "},
    {"id": "forwarded", "title": "Forwarded to email", "status": "forwarded", "kinds": [],
     "body": "Thanks for your feedback entry. We have forwarded it to the colleagues in charge, who will answer you by email."},
    {"id": "rejected", "title": "Rejected", "status": "declined", "kinds": [],
     "body": "Thanks for your feedback entry. We have looked at it and decided not to follow it up. "},
    {"id": "planned", "title": "Planned", "status": "planned", "kinds": ["error", "feature", "proposal"],
     "body": "Good news: this is now planned. We will inform you when work on it starts."},
    {"id": "in-progress", "title": "Work has started", "status": "in_progress", "kinds": ["error", "feature", "proposal"],
     "body": "We have started working on this. We will inform you when it is released."},
    {"id": "bug-fixed", "title": "Bug fixed", "status": "shipped", "kinds": ["error"],
     "body": "The bug you reported is fixed in the latest release. Thanks for your help - tell us if it still happens."},
    {"id": "feature-shipped", "title": "Feature released", "status": "shipped", "kinds": ["feature", "proposal"],
     "body": "What you asked for is in the latest release. Thanks for the suggestion - tell us how it works for you."},
    {"id": "inquiry-received", "title": "Inquiry received", "status": "accepted", "kinds": ["inquiry"],
     "body": "Thanks for your inquiry. We are looking at the task and will come back to you with an offer."},
)


# Raised when reply_texts.json gains a language: a database made before gets the new texts.
REPLY_TEXTS_VERSION = "2"


def texts_of(reply_id: str) -> dict[str, str]:
    """A seeded reply in the other languages (reply_texts.json, beside this
    file): the languages the applications are translated into."""
    data = json.loads(resources.files(__package__).joinpath("reply_texts.json").read_text(encoding="utf-8"))
    return dict(data.get(reply_id, {}))


def seed_products() -> list[dict]:
    """The list the service starts with (products.json, beside this file;
    the UltraFeedback app is built with the same file as its offline copy)."""
    data = json.loads(resources.files(__package__).joinpath("products.json").read_text(encoding="utf-8"))
    return list(data["products"])


def words_of(text: str) -> list[str]:
    """The words a title is compared by: lower case, three letters or more,
    each once, at most eight."""
    out: list[str] = []
    word = ""
    for ch in text.lower() + " ":
        if ch.isalnum():
            word += ch
            continue
        if len(word) >= 3 and word not in out:
            out.append(word)
        word = ""
    return out[:8]


class FeedbackStore:
    def __init__(self, url: str) -> None:
        self._db = Database(url)
        db = self._db
        self._key = db.ident("key")
        db.script([
            f"CREATE TABLE IF NOT EXISTS meta ({self._key} {db.text_key} PRIMARY KEY, value TEXT NOT NULL)",
            f"""CREATE TABLE IF NOT EXISTS products (
                id {db.text_key} PRIMARY KEY, name TEXT NOT NULL, kind TEXT NOT NULL, description TEXT NOT NULL, icon TEXT NOT NULL,
                internal INTEGER NOT NULL DEFAULT 0, retired INTEGER NOT NULL DEFAULT 0, components TEXT NOT NULL,
                assignee TEXT NOT NULL DEFAULT '')""",
            f"""CREATE TABLE IF NOT EXISTS items (
                id {db.serial} PRIMARY KEY, kind {db.text_key} NOT NULL, product {db.text_key} NOT NULL, product_other TEXT NOT NULL,
                component TEXT NOT NULL, title TEXT NOT NULL, title_lower TEXT NOT NULL, body TEXT NOT NULL, fields TEXT NOT NULL,
                private INTEGER NOT NULL DEFAULT 0, status {db.text_key} NOT NULL, priority TEXT NOT NULL DEFAULT '',
                assignee TEXT NOT NULL DEFAULT '', release_target TEXT NOT NULL DEFAULT '', duplicate_of BIGINT NOT NULL DEFAULT 0,
                author_id {db.text_key} NOT NULL, author_name TEXT NOT NULL, votes INTEGER NOT NULL DEFAULT 0,
                comments INTEGER NOT NULL DEFAULT 0, created_at {db.text_key} NOT NULL, updated_at {db.text_key} NOT NULL,
                team_activity_at {db.text_key} NOT NULL DEFAULT '', language {db.text_key} NOT NULL DEFAULT '')""",
            f"""CREATE TABLE IF NOT EXISTS entries (
                id {db.serial} PRIMARY KEY, item_id BIGINT NOT NULL, kind TEXT NOT NULL, author_id {db.text_key} NOT NULL,
                author_name TEXT NOT NULL, staff INTEGER NOT NULL DEFAULT 0, body TEXT NOT NULL, created_at {db.text_key} NOT NULL)""",
            f"CREATE TABLE IF NOT EXISTS votes (item_id BIGINT NOT NULL, user_id {db.text_key} NOT NULL, PRIMARY KEY (item_id, user_id))",
            f"CREATE TABLE IF NOT EXISTS follows (item_id BIGINT NOT NULL, user_id {db.text_key} NOT NULL, PRIMARY KEY (item_id, user_id))",
            f"""CREATE TABLE IF NOT EXISTS seen (item_id BIGINT NOT NULL, user_id {db.text_key} NOT NULL, entry_id BIGINT NOT NULL,
                PRIMARY KEY (item_id, user_id))""",
            f"""CREATE TABLE IF NOT EXISTS attachments (
                id {db.serial} PRIMARY KEY, item_id BIGINT NOT NULL, name TEXT NOT NULL, media_type TEXT NOT NULL, size BIGINT NOT NULL,
                sha256 TEXT NOT NULL, author_id {db.text_key} NOT NULL, created_at TEXT NOT NULL)""",
            f"""CREATE TABLE IF NOT EXISTS replies (
                id {db.text_key} PRIMARY KEY, title TEXT NOT NULL, body TEXT NOT NULL, status TEXT NOT NULL DEFAULT '',
                kinds TEXT NOT NULL, position INTEGER NOT NULL DEFAULT 0, texts TEXT)""",
            # Where the team's answer is mailed to, and whether the person wants that.
            f"""CREATE TABLE IF NOT EXISTS people (
                id {db.text_key} PRIMARY KEY, email TEXT NOT NULL, mail INTEGER NOT NULL DEFAULT 1)""",
        ])
        # Columns a database made by an earlier version does not have yet.
        if "language" not in db.columns("items"):
            db.execute(f"ALTER TABLE items ADD COLUMN language {db.text_key} NOT NULL DEFAULT ''")
        if "texts" not in db.columns("replies"):
            db.execute("ALTER TABLE replies ADD COLUMN texts TEXT")
        db.create_index("items_author", "items", "author_id")
        db.create_index("items_listing", "items", "private, kind, status")
        db.create_index("entries_item", "entries", "item_id")
        db.create_index("attachments_item", "attachments", "item_id")
        if not self.meta("schema"):
            self.set_meta("schema", str(SCHEMA))
        self._seed()

    def close(self) -> None:
        self._db.close()

    # ----- meta -----
    def meta(self, key: str) -> str:
        row = self._db.fetchone(f"SELECT value FROM meta WHERE {self._key} = ?", (key,))
        return row["value"] if row else ""

    def set_meta(self, key: str, value: str) -> None:
        self._db.execute(self._db.upsert("meta", self._key, "value"), (key, value))

    # ----- the products -----
    def _seed(self) -> None:
        """A product of the seed list the database does not have yet is
        added; one it has is left as the team last set it."""
        have = {row["id"] for row in self._db.fetchall("SELECT id FROM products")}
        for p in seed_products():
            if p["id"] not in have:
                self.put_product(p["id"], name=p["name"], kind=p["kind"], description=p.get("description", ""), icon=p.get("icon", ""),
                                 internal=bool(p.get("internal")), retired=False, components=list(p.get("components", [])))
        # The standard replies once: one the team removed stays removed.
        if not self.meta("replies_seeded"):
            for position, r in enumerate(SEED_REPLIES):
                if not self.reply(r["id"]):
                    self.put_reply(r["id"], title=r["title"], body=r["body"], status=r["status"], kinds=list(r["kinds"]), position=position * 10,
                                   texts=texts_of(r["id"]))
            self.set_meta("replies_seeded", "1")
        # The translations that came later: given to a seeded reply that has none and still reads as it was seeded.
        # A language the team wrote itself is never touched.
        if self.meta("reply_texts_seeded") != REPLY_TEXTS_VERSION:
            for r in SEED_REPLIES:
                have = self.reply(r["id"])
                if not have or have["body"] != r["body"]:
                    continue
                texts = {**texts_of(r["id"]), **have["texts"]}
                if texts != have["texts"]:
                    self.put_reply(r["id"], title=have["title"], body=have["body"], status=have["status"], kinds=have["kinds"], texts=texts)
            self.set_meta("reply_texts_seeded", REPLY_TEXTS_VERSION)

    # ----- the people: an address for the team's answers -----
    def remember_person(self, person_id: str, email: str) -> None:
        have = self._db.fetchone("SELECT email FROM people WHERE id = ?", (person_id,))
        if not have:
            self._db.execute("INSERT INTO people (id, email, mail) VALUES (?, ?, 1)", (person_id, email))
        elif have["email"] != email:
            self._db.execute("UPDATE people SET email = ? WHERE id = ?", (email, person_id))

    def person(self, person_id: str) -> dict:
        row = self._db.fetchone("SELECT * FROM people WHERE id = ?", (person_id,))
        return {"email": row["email"], "mail": bool(row["mail"])} if row else {"email": "", "mail": True}

    def set_mail(self, person_id: str, on: bool) -> None:
        self._db.execute("UPDATE people SET mail = ? WHERE id = ?", (int(on), person_id))

    # ----- the standard replies -----
    @staticmethod
    def _reply(row: dict) -> dict:
        return {"id": row["id"], "title": row["title"], "body": row["body"], "status": row["status"], "kinds": _json(row["kinds"], []),
                "position": int(row["position"]), "texts": _json(row.get("texts"), {})}

    def replies(self) -> list[dict]:
        rows = [self._reply(r) for r in self._db.fetchall("SELECT * FROM replies")]
        rows.sort(key=lambda r: (r["position"], r["title"].lower()))
        return rows

    def reply(self, reply_id: str) -> dict | None:
        row = self._db.fetchone("SELECT * FROM replies WHERE id = ?", (reply_id,))
        return self._reply(row) if row else None

    def put_reply(self, reply_id: str, *, title: str, body: str, status: str = "", kinds: list[str] | None = None,
                  position: int | None = None, texts: dict[str, str] | None = None) -> dict:
        have = self.reply(reply_id)
        if texts is None:
            texts = have["texts"] if have else {}
        if position is None:
            position = have["position"] if have else max([r["position"] for r in self.replies()] + [0]) + 10
        values = (title, body, status, json.dumps(kinds or []), int(position), json.dumps(texts, ensure_ascii=False))
        if have:
            self._db.execute("UPDATE replies SET title = ?, body = ?, status = ?, kinds = ?, position = ?, texts = ? WHERE id = ?",
                             values + (reply_id,))
        else:
            self._db.execute("INSERT INTO replies (title, body, status, kinds, position, texts, id) VALUES (?, ?, ?, ?, ?, ?, ?)",
                             values + (reply_id,))
        return self.reply(reply_id)   # type: ignore[return-value]

    def delete_reply(self, reply_id: str) -> None:
        self._db.execute("DELETE FROM replies WHERE id = ?", (reply_id,))

    @staticmethod
    def _product(row: dict) -> dict:
        return {"id": row["id"], "name": row["name"], "kind": row["kind"], "description": row["description"], "icon": row["icon"],
                "internal": bool(row["internal"]), "retired": bool(row["retired"]), "components": _json(row["components"], []),
                "assignee": row["assignee"]}

    def products(self, *, everything: bool = False) -> list[dict]:
        """The picker's list: the apps then the libraries, each by name. The
        internal and the retired ones only for the team."""
        rows = [self._product(r) for r in self._db.fetchall("SELECT * FROM products")]
        if not everything:
            rows = [r for r in rows if not r["internal"] and not r["retired"]]
        # The framework leads its group; the rest follow by name.
        rows.sort(key=lambda r: (PRODUCT_KINDS.index(r["kind"]) if r["kind"] in PRODUCT_KINDS else 9, r["id"] != "lib.ultracanvas", r["name"].lower()))
        return rows

    def product(self, product_id: str) -> dict | None:
        row = self._db.fetchone("SELECT * FROM products WHERE id = ?", (product_id,))
        return self._product(row) if row else None

    def put_product(self, product_id: str, *, name: str, kind: str, description: str = "", icon: str = "", internal: bool = False,
                    retired: bool = False, components: list[str] | None = None, assignee: str = "") -> dict:
        values = (name, kind, description, icon, int(internal), int(retired), json.dumps(components or [], ensure_ascii=False), assignee)
        if self.product(product_id):
            self._db.execute("UPDATE products SET name = ?, kind = ?, description = ?, icon = ?, internal = ?, retired = ?, components = ?, assignee = ? "
                             "WHERE id = ?", values + (product_id,))
        else:
            self._db.execute("INSERT INTO products (name, kind, description, icon, internal, retired, components, assignee, id) "
                             "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)", values + (product_id,))
        return self.product(product_id)   # type: ignore[return-value]

    # ----- the items -----
    def _item(self, row: dict, *, viewer: str = "", staff: bool = False) -> dict:
        """An item as `viewer` may read it: the private fields only for the
        author and the team."""
        own = bool(viewer) and viewer == row["author_id"]
        fields = _json(row["fields"], {})
        if not (own or staff):
            fields = {k: v for k, v in fields.items() if k not in PRIVATE_FIELDS}
        out = {"id": int(row["id"]), "kind": row["kind"], "product": row["product"], "product_other": row["product_other"],
               "component": row["component"], "title": row["title"], "body": row["body"], "fields": fields, "private": bool(row["private"]),
               "status": row["status"], "release_target": row["release_target"], "duplicate_of": int(row["duplicate_of"]),
               "author_name": row["author_name"], "own": own, "votes": int(row["votes"]), "comments": int(row["comments"]),
               "created_at": row["created_at"], "updated_at": row["updated_at"]}
        if staff:
            # The language the sender's app spoke: the one the team answers in.
            out.update({"priority": row["priority"], "assignee": row["assignee"], "author_id": row["author_id"],
                        "language": row.get("language") or ""})
        if viewer:
            out["voted"] = self._db.fetchone("SELECT 1 AS x FROM votes WHERE item_id = ? AND user_id = ?", (row["id"], viewer)) is not None
            out["following"] = self._db.fetchone("SELECT 1 AS x FROM follows WHERE item_id = ? AND user_id = ?", (row["id"], viewer)) is not None
        return out

    def raw_item(self, item_id: int) -> dict | None:
        return self._db.fetchone("SELECT * FROM items WHERE id = ?", (item_id,))

    def item(self, item_id: int, *, viewer: str = "", staff: bool = False) -> dict | None:
        """The item, or None when there is none or `viewer` may not read it."""
        row = self.raw_item(item_id)
        if not row:
            return None
        if row["private"] and not staff and row["author_id"] != viewer:
            return None
        return self._item(row, viewer=viewer, staff=staff)

    def add_item(self, *, kind: str, product: str, product_other: str, component: str, title: str, body: str, fields: dict[str, str],
                 private: bool, author_id: str, author_name: str, language: str = "") -> dict:
        now = now_iso()
        assignee = (self.product(product) or {}).get("assignee", "")
        self._db.execute(
            "INSERT INTO items (kind, product, product_other, component, title, title_lower, body, fields, private, status, assignee, author_id, "
            "author_name, votes, comments, created_at, updated_at, language) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'new', ?, ?, ?, 1, 0, ?, ?, ?)",
            (kind, product, product_other, component, title, title.lower(), body, json.dumps(fields, ensure_ascii=False), int(private), assignee,
             author_id, author_name, now, now, language))
        item_id = self._db.last_id()
        # Whoever writes an item votes for it and follows it.
        self._db.execute("INSERT INTO votes (item_id, user_id) VALUES (?, ?)", (item_id, author_id))
        self._db.execute("INSERT INTO follows (item_id, user_id) VALUES (?, ?)", (item_id, author_id))
        self.mark_seen(item_id, author_id)
        return self.item(item_id, viewer=author_id)   # type: ignore[return-value]

    def items_by(self, author_id: str, since: str) -> int:
        row = self._db.fetchone("SELECT COUNT(*) AS n FROM items WHERE author_id = ? AND created_at >= ?", (author_id, since))
        return int(row["n"]) if row else 0

    def entries_by(self, author_id: str, since: str) -> int:
        row = self._db.fetchone("SELECT COUNT(*) AS n FROM entries WHERE author_id = ? AND kind = 'comment' AND created_at >= ?", (author_id, since))
        return int(row["n"]) if row else 0

    def list_items(self, *, viewer: str = "", staff: bool = False, mine: bool = False, kind: str = "", product: str = "", status: str = "",
                   statuses: tuple[str, ...] = (), assignee: str | None = None, query: str = "", sort: str = "top", offset: int = 0,
                   limit: int = 50) -> tuple[list[dict], int]:
        """A page of items and how many there are in all. Without `staff` or
        `mine` only the public ones."""
        where: list[str] = []
        params: list[Any] = []
        if mine:
            where.append("author_id = ?")
            params.append(viewer)
        elif not staff:
            where.append("private = 0")
        if kind:
            where.append("kind = ?")
            params.append(kind)
        if product:
            where.append("product = ?")
            params.append(product)
        if status == "open":
            where.append("status NOT IN (" + ", ".join("?" for _ in CLOSED_STATUSES) + ")")
            params.extend(CLOSED_STATUSES)
        elif status:
            where.append("status = ?")
            params.append(status)
        if statuses:
            where.append("status IN (" + ", ".join("?" for _ in statuses) + ")")
            params.extend(statuses)
        if assignee is not None:
            where.append("assignee = ?")
            params.append(assignee)
        for word in words_of(query):
            where.append("(title_lower LIKE ? OR LOWER(body) LIKE ?)")
            params.extend(["%" + word + "%", "%" + word + "%"])
        clause = (" WHERE " + " AND ".join(where)) if where else ""
        order = {"top": "votes DESC, id DESC", "new": "id DESC", "active": "updated_at DESC, id DESC", "old": "id ASC"}.get(sort, "votes DESC, id DESC")
        total = self._db.fetchone("SELECT COUNT(*) AS n FROM items" + clause, params)
        rows = self._db.fetchall(f"SELECT * FROM items{clause} ORDER BY {order} LIMIT {int(limit)} OFFSET {int(offset)}", params)
        return [self._item(r, viewer=viewer, staff=staff) for r in rows], int(total["n"]) if total else 0

    def similar(self, title: str, *, kind: str = "", limit: int = 5) -> list[dict]:
        """The public items whose titles share the most words with this one:
        what a person is shown before they write the same thing again."""
        words = words_of(title)
        if not words:
            return []
        score = " + ".join("(CASE WHEN title_lower LIKE ? THEN 1 ELSE 0 END)" for _ in words)
        params: list[Any] = ["%" + w + "%" for w in words]
        where = "private = 0 AND status <> 'duplicate'"
        if kind:
            where += " AND kind = ?"
        rows = self._db.fetchall(f"SELECT * FROM (SELECT items.*, ({score}) AS score FROM items WHERE {where}) scored WHERE score > 0 "
                                 f"ORDER BY score DESC, votes DESC, id DESC LIMIT {int(limit)}", params + ([kind] if kind else []))
        # One shared word is a match only for a one-word title.
        need = 1 if len(words) == 1 else 2
        return [self._item(r) for r in rows if int(r["score"]) >= need]

    def update_item(self, item_id: int, **changes: Any) -> None:
        if not changes:
            return
        changes["updated_at"] = now_iso()
        if "title" in changes:
            changes["title_lower"] = str(changes["title"]).lower()
        columns = ", ".join(f"{name} = ?" for name in changes)
        self._db.execute(f"UPDATE items SET {columns} WHERE id = ?", list(changes.values()) + [item_id])

    # ----- the thread -----
    def add_entry(self, item_id: int, *, kind: str, author_id: str, author_name: str, staff: bool, body: str) -> dict:
        """`kind` is comment (anyone who may read the item), note (the team,
        for the team) or status (a change of status, written by the service)."""
        now = now_iso()
        self._db.execute("INSERT INTO entries (item_id, kind, author_id, author_name, staff, body, created_at) VALUES (?, ?, ?, ?, ?, ?, ?)",
                         (item_id, kind, author_id, author_name, int(staff), body, now))
        entry_id = self._db.last_id()
        changes: dict[str, Any] = {}
        if kind == "comment":
            row = self.raw_item(item_id)
            changes["comments"] = int(row["comments"]) + 1 if row else 1
        if staff and kind != "note":
            changes["team_activity_at"] = now
        if changes:
            self.update_item(item_id, **changes)
        return {"id": entry_id, "item_id": item_id, "kind": kind, "author_name": author_name, "staff": staff, "body": body, "created_at": now}

    def entries(self, item_id: int, *, viewer: str = "", staff: bool = False) -> list[dict]:
        rows = self._db.fetchall("SELECT * FROM entries WHERE item_id = ? ORDER BY id ASC", (item_id,))
        return [{"id": int(r["id"]), "kind": r["kind"], "author_name": r["author_name"], "staff": bool(r["staff"]), "body": r["body"],
                 "own": bool(viewer) and r["author_id"] == viewer, "created_at": r["created_at"]}
                for r in rows if staff or r["kind"] != "note"]

    # ----- votes, follows, what was read -----
    def set_vote(self, item_id: int, user_id: str, on: bool) -> int:
        have = self._db.fetchone("SELECT 1 AS x FROM votes WHERE item_id = ? AND user_id = ?", (item_id, user_id)) is not None
        if on and not have:
            self._db.execute("INSERT INTO votes (item_id, user_id) VALUES (?, ?)", (item_id, user_id))
        elif not on and have:
            self._db.execute("DELETE FROM votes WHERE item_id = ? AND user_id = ?", (item_id, user_id))
        row = self._db.fetchone("SELECT COUNT(*) AS n FROM votes WHERE item_id = ?", (item_id,))
        votes = int(row["n"]) if row else 0
        self._db.execute("UPDATE items SET votes = ? WHERE id = ?", (votes, item_id))
        return votes

    def set_follow(self, item_id: int, user_id: str, on: bool) -> None:
        have = self._db.fetchone("SELECT 1 AS x FROM follows WHERE item_id = ? AND user_id = ?", (item_id, user_id)) is not None
        if on and not have:
            self._db.execute("INSERT INTO follows (item_id, user_id) VALUES (?, ?)", (item_id, user_id))
        elif not on and have:
            self._db.execute("DELETE FROM follows WHERE item_id = ? AND user_id = ?", (item_id, user_id))

    def merge(self, duplicate_id: int, into_id: int) -> None:
        """The duplicate's votes and followers counted on the item it
        repeats, each person once."""
        for table in ("votes", "follows"):
            have = {r["user_id"] for r in self._db.fetchall(f"SELECT user_id FROM {table} WHERE item_id = ?", (into_id,))}
            for row in self._db.fetchall(f"SELECT user_id FROM {table} WHERE item_id = ?", (duplicate_id,)):
                if row["user_id"] not in have:
                    self._db.execute(f"INSERT INTO {table} (item_id, user_id) VALUES (?, ?)", (into_id, row["user_id"]))
        row = self._db.fetchone("SELECT COUNT(*) AS n FROM votes WHERE item_id = ?", (into_id,))
        self._db.execute("UPDATE items SET votes = ? WHERE id = ?", (int(row["n"]) if row else 0, into_id))

    def mark_seen(self, item_id: int, user_id: str) -> None:
        """Everything on the item so far is read. What is read is counted
        by the thread's entries, not by the clock: an answer written in the
        second a person last looked is still news."""
        row = self._db.fetchone("SELECT MAX(id) AS last FROM entries WHERE item_id = ?", (item_id,))
        last = int(row["last"]) if row and row["last"] is not None else 0
        if self._db.fetchone("SELECT 1 AS x FROM seen WHERE item_id = ? AND user_id = ?", (item_id, user_id)):
            self._db.execute("UPDATE seen SET entry_id = ? WHERE item_id = ? AND user_id = ?", (last, item_id, user_id))
        else:
            self._db.execute("INSERT INTO seen (item_id, user_id, entry_id) VALUES (?, ?, ?)", (item_id, user_id, last))

    def unread(self, item_id: int, user_id: str) -> int:
        """How many entries others wrote on the item since this person last
        read it (the team's notes never count)."""
        row = self._db.fetchone("SELECT entry_id FROM seen WHERE item_id = ? AND user_id = ?", (item_id, user_id))
        count = self._db.fetchone("SELECT COUNT(*) AS n FROM entries WHERE item_id = ? AND kind <> 'note' AND author_id <> ? AND id > ?",
                                  (item_id, user_id, int(row["entry_id"]) if row else 0))
        return int(count["n"]) if count else 0

    def followed(self, user_id: str) -> list[int]:
        return [int(r["item_id"]) for r in self._db.fetchall("SELECT item_id FROM follows WHERE user_id = ? ORDER BY item_id DESC", (user_id,))]

    # ----- attachments -----
    def add_attachment(self, item_id: int, *, name: str, media_type: str, size: int, sha256: str, author_id: str) -> dict:
        self._db.execute("INSERT INTO attachments (item_id, name, media_type, size, sha256, author_id, created_at) VALUES (?, ?, ?, ?, ?, ?, ?)",
                         (item_id, name, media_type, size, sha256, author_id, now_iso()))
        return self.attachment(self._db.last_id())   # type: ignore[return-value]

    def attachment(self, attachment_id: int) -> dict | None:
        row = self._db.fetchone("SELECT * FROM attachments WHERE id = ?", (attachment_id,))
        if not row:
            return None
        return {"id": int(row["id"]), "item_id": int(row["item_id"]), "name": row["name"], "media_type": row["media_type"], "size": int(row["size"]),
                "sha256": row["sha256"], "created_at": row["created_at"]}

    def attachments(self, item_id: int) -> list[dict]:
        rows = self._db.fetchall("SELECT id FROM attachments WHERE item_id = ? ORDER BY id ASC", (item_id,))
        return [a for a in (self.attachment(int(r["id"])) for r in rows) if a]

    # ----- the numbers -----
    def counts(self) -> dict[str, Any]:
        """What the team's dashboard shows: how many items there are by kind
        and by status, how many are open, how many of those nobody has taken
        or looked at yet, how many came in the last seven days, and the
        products with the most open items."""
        by_kind = {r["kind"]: int(r["n"]) for r in self._db.fetchall("SELECT kind, COUNT(*) AS n FROM items GROUP BY kind")}
        by_status = {r["status"]: int(r["n"]) for r in self._db.fetchall("SELECT status, COUNT(*) AS n FROM items GROUP BY status")}
        marks = ", ".join("?" for _ in CLOSED_STATUSES)
        is_open = f"status NOT IN ({marks})"
        one = lambda sql, params=(): int((self._db.fetchone(sql, tuple(params)) or {"n": 0})["n"])   # noqa: E731
        open_by_kind = {r["kind"]: int(r["n"]) for r in
                        self._db.fetchall(f"SELECT kind, COUNT(*) AS n FROM items WHERE {is_open} GROUP BY kind", CLOSED_STATUSES)}
        by_product = [{"product": r["product"], "open": int(r["n"])} for r in
                      self._db.fetchall(f"SELECT product, COUNT(*) AS n FROM items WHERE {is_open} GROUP BY product", CLOSED_STATUSES)]
        by_product.sort(key=lambda r: (-r["open"], r["product"]))
        return {"items": sum(by_kind.values()), "by_kind": by_kind, "by_status": by_status,
                "open": sum(open_by_kind.values()), "open_by_kind": open_by_kind,
                "unassigned": one(f"SELECT COUNT(*) AS n FROM items WHERE {is_open} AND assignee = ?", CLOSED_STATUSES + ("",)),
                "new_week": one("SELECT COUNT(*) AS n FROM items WHERE created_at >= ?", (iso_before(7 * 86400),)),
                "by_product": by_product[:12]}
