"""The HTTP API of the feedback service.

Anyone (the public board is read without signing in):
  GET  /v1/products                     the picker: every app, the framework and each library ({id, name, kind, description, icon, components})
  GET  /v1/kinds                        the kinds of item and the statuses each goes through
  GET  /v1/items[?kind=&product=&status=&q=&sort=top|new|active&offset=&limit=]   the public items -> {items, total}
  GET  /v1/items/similar?title=[&kind=] the public items a new title resembles: shown before a person writes the same again
  GET  /v1/items/{id}                   a public item with its thread and the names of its attachments
  GET  /v1/roadmap                      the public items planned, in progress and shipped -> {planned, in_progress, shipped}
  GET  /healthz
A signed-in person (Authorization: Bearer <UltraAccount access token>, checked with the account's userinfo):
  GET  /v1/me                           {id, name, mail}: mail - whether the team's answers are mailed too
  PUT  /v1/me/settings                  {mail}
  POST /v1/items                        {kind, product, product_other?, component?, title, body, fields?, private?, language?} -> the item
  GET  /v1/me/items                     their own items, the private ones too, each with `unread`; GET /v1/me/following the ones they follow
  GET  /v1/items/{id}                   as above, and their own private ones, with the private fields and `voted`, `following`
  POST /v1/items/{id}/comments          {body}
  PUT  /v1/items/{id}/vote, DELETE ...  -> {votes, voted}; PUT /v1/items/{id}/follow, DELETE ...
  POST /v1/items/{id}/seen              the item read: its unread count is nought again
  POST /v1/items/{id}/attachments?name= the file's bytes as the body (their own item only) -> the attachment
  GET  /v1/items/{id}/attachments/{aid} the bytes (the author and the team only: a screenshot shows a person's screen)
The team (Authorization: Bearer <staff token or operator session>; an auditor reads, the other roles write):
  GET  /v1/admin/me
  GET  /v1/admin/items[?kind=&product=&status=&assignee=&q=&sort=&offset=&limit=]   every item, private ones included
  GET  /v1/admin/items/{id}             with the team's notes, the priority, the assignee, the author's account id
  PUT  /v1/admin/items/{id}             {status?, priority?, assignee?, release_target?, kind?, product?, product_other?, component?, private?, title?}
  POST /v1/admin/items/{id}/comments    {body, internal?}: an answer the person reads, or a note for the team
                                        (an answer is also mailed to the sender, in their language)
  POST /v1/admin/items/{id}/forward     {to, note?}: the item mailed to a colleague, who answers the sender by
                                        email (Reply-To); it becomes "forwarded"
  POST /v1/admin/items/{id}/merge       {into}: a duplicate - its votes and followers go to the other item
  GET  /v1/admin/products               every product, the internal and the retired ones too
  PUT  /v1/admin/products/{id}          {name, kind, description?, icon?, internal?, retired?, components?, assignee?}
  GET  /v1/admin/stats

Errors are {"error", "error_description"} with a 4xx status.

Version: 0.1.0
"""

from __future__ import annotations

import hashlib
import hmac
import logging
import mimetypes
import re
from pathlib import Path
from typing import Any

from fastapi import BackgroundTasks, FastAPI, Header, HTTPException, Request
from fastapi.responses import FileResponse, JSONResponse, PlainTextResponse
from pydantic import BaseModel, Field
from starlette.concurrency import run_in_threadpool

from ultrastore_db.operator_session import verify as verify_session

from . import __version__
from .account import AccountError, CachedVerifier, Person, Verifier, account_service_verifier
from .config import Settings
from .mail import Mailer, answer_mail, forward_mail, mailer_from_settings
from .store import (CLOSED_STATUSES, KINDS, MAX_FIELD_CHARS, MAX_FIELDS, OTHER_PRODUCT, PRIORITIES, PRODUCT_KINDS, ROADMAP_STATUSES, STATUSES,
                    FeedbackStore, iso_before)

WRITING_ROLES = ("admin", "support", "reviewer")
PRODUCT_ID = re.compile(r"^(app|lib)\.[a-z0-9][a-z0-9_-]{0,62}$")
REPLY_ID = re.compile(r"^[a-z0-9][a-z0-9-]{0,39}$")
FIELD_NAME = re.compile(r"^[a-z][a-z0-9_]{0,31}$")


LANGUAGE_TAG = re.compile(r"^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8}){0,2}$")


def language_tag(tag: str) -> str:
    """A language tag as it is kept, or "" for what is none."""
    tag = tag.strip().replace("_", "-")
    return tag if LANGUAGE_TAG.match(tag) else ""


class ItemBody(BaseModel):
    kind: str = Field(max_length=16)
    product: str = Field(default="", max_length=80)
    product_other: str = Field(default="", max_length=120)
    component: str = Field(default="", max_length=120)
    title: str = Field(min_length=1, max_length=200)
    body: str = Field(default="", max_length=20000)
    fields: dict[str, str] = Field(default_factory=dict)
    private: bool = False
    language: str = Field(default="", max_length=16)   # the language the sender's app speaks: "de", "pt-BR"


class CommentBody(BaseModel):
    body: str = Field(min_length=1, max_length=20000)


class StaffCommentBody(BaseModel):
    body: str = Field(min_length=1, max_length=20000)
    internal: bool = False
    # The status the item takes with the answer (a standard reply sets one).
    status: str | None = Field(default=None, max_length=16)


class MySettings(BaseModel):
    mail: bool            # whether the team's answers are also mailed


class ForwardBody(BaseModel):
    to: str = Field(min_length=3, max_length=254)
    note: str = Field(default="", max_length=4000)


EMAIL = re.compile(r"^[^@\s<>,;]+@[^@\s<>,;]+\.[^@\s<>,;]+$")


class ReplyBody(BaseModel):
    title: str = Field(min_length=1, max_length=120)
    body: str = Field(min_length=1, max_length=20000)
    status: str = Field(default="", max_length=16)
    kinds: list[str] = Field(default_factory=list, max_length=8)
    position: int | None = None
    texts: dict[str, str] | None = None                 # the text in other languages, by language tag; None keeps them


class ItemUpdate(BaseModel):
    status: str | None = Field(default=None, max_length=16)
    priority: str | None = Field(default=None, max_length=16)
    assignee: str | None = Field(default=None, max_length=120)
    release_target: str | None = Field(default=None, max_length=40)
    kind: str | None = Field(default=None, max_length=16)
    product: str | None = Field(default=None, max_length=80)
    product_other: str | None = Field(default=None, max_length=120)
    component: str | None = Field(default=None, max_length=120)
    private: bool | None = None
    title: str | None = Field(default=None, min_length=1, max_length=200)


class MergeBody(BaseModel):
    into: int


class ProductBody(BaseModel):
    name: str = Field(min_length=1, max_length=120)
    kind: str = Field(max_length=16)
    description: str = Field(default="", max_length=300)
    icon: str = Field(default="", max_length=80)
    internal: bool = False
    retired: bool = False
    components: list[str] = Field(default_factory=list, max_length=60)
    assignee: str = Field(default="", max_length=120)


def create_app(settings: Settings | None = None, verifier: Verifier | None = None, mailer: Mailer | None = None) -> FastAPI:
    settings = settings or Settings.from_environment()
    send_mail = mailer or mailer_from_settings(settings.smtp_url, settings.mail_from)
    known_mail: dict[str, str] = {}   # the addresses already written down, so a request does not write again
    store = FeedbackStore(settings.database)
    verify_person = verifier or CachedVerifier(account_service_verifier(settings.account_url), settings.account_cache_seconds)
    attachment_dir = Path(settings.attachment_dir) if settings.attachment_dir else None

    app = FastAPI(title="UltraFeedback service", version=__version__)
    app.state.store = store

    @app.exception_handler(HTTPException)
    async def http_error(_request: Request, exc: HTTPException):
        content = exc.detail if isinstance(exc.detail, dict) else {"error": "error", "error_description": str(exc.detail)}
        return JSONResponse(status_code=exc.status_code, content=content)

    def error(status: int, code: str, description: str) -> HTTPException:
        return HTTPException(status_code=status, detail={"error": code, "error_description": description})

    # ----- who is asking -----
    def bearer(authorization: str | None) -> str:
        return (authorization or "").removeprefix("Bearer ").strip()

    async def person(authorization: str | None) -> Person:
        """The signed-in person, or 401."""
        token = bearer(authorization)
        if not token:
            raise error(401, "sign_in_required", "Sign in with your UltraAccount to do this")
        try:
            who = await run_in_threadpool(verify_person, token)
        except AccountError as e:
            raise error(e.status, e.code, e.description) from e
        # Their address, for the team's answers: kept as the account service last said it.
        if known_mail.get(who.id) != who.email:
            store.remember_person(who.id, who.email)
            if len(known_mail) > 10000:
                known_mail.clear()
            known_mail[who.id] = who.email
        return who

    def mail_quietly(to: str, subject: str, text: str, reply_to: str = "") -> None:
        """After the answer: a mail server that is down fails no request."""
        try:
            send_mail(to, subject, text, reply_to)   # type: ignore[misc]
        except Exception:   # noqa: BLE001 - whatever the mail server says
            logging.getLogger("ultrafeedback.mail").warning("a mail could not be sent")

    async def reader(authorization: str | None) -> Person | None:
        """The person when a token came with the request, nobody without
        one: the board is read by anyone."""
        return await person(authorization) if bearer(authorization) else None

    def staff(authorization: str | None, *, writing: bool = False) -> dict:
        token = bearer(authorization)
        if settings.staff_token and token and hmac.compare_digest(token, settings.staff_token):
            return {"id": "", "name": "The ULTRA OS team", "role": "admin"}
        session = verify_session(settings.operator_session_secret, token)
        if not session:
            raise error(401, "unauthorized", "The staff token is missing or wrong, or the session is over: sign in again")
        if writing and session["role"] not in WRITING_ROLES:
            raise error(403, "forbidden", f"The role {session['role']} reads the feedback and changes nothing")
        return {"id": str(session.get("id", "")), "name": str(session.get("name", "")) or "The ULTRA OS team", "role": session["role"]}

    # ----- checks -----
    def clean_fields(fields: dict[str, str]) -> dict[str, str]:
        if len(fields) > MAX_FIELDS:
            raise error(400, "too_many_fields", f"A form has at most {MAX_FIELDS} fields")
        out: dict[str, str] = {}
        for name, value in fields.items():
            if not FIELD_NAME.match(name):
                raise error(400, "bad_field", f"{name!r} is not a field name")
            if len(value) > MAX_FIELD_CHARS:
                raise error(400, "field_too_long", f"The field {name} is longer than {MAX_FIELD_CHARS} characters")
            if value.strip():
                out[name] = value.strip()
        return out

    def check_product(kind: str, product: str, product_other: str, component: str, *, for_staff: bool) -> tuple[str, str, str]:
        """(product, product_other, component) as they are stored. An error
        report and a feature wish name what they are about; a proposal and
        an inquiry may leave it open."""
        product, product_other, component = product.strip(), product_other.strip(), component.strip()
        if not product:
            if kind in ("error", "feature"):
                raise error(400, "product_required", "Choose the app or library this is about, or Other")
            return "", "", ""
        if product == OTHER_PRODUCT:
            if not product_other:
                raise error(400, "product_other_required", "Name the app, library or service this is about")
            return OTHER_PRODUCT, product_other, ""
        known = store.product(product)
        if not known or ((known["internal"] or known["retired"]) and not for_staff):
            raise error(400, "no_such_product", "That app or library is not on the list: choose Other and name it")
        if component and component not in known["components"]:
            raise error(400, "no_such_component", f"{known['name']} has no part called {component!r}")
        return product, "", component

    def item_or_404(item_id: int, *, viewer: str = "", as_staff: bool = False) -> dict:
        found = store.item(item_id, viewer=viewer, staff=as_staff)
        if not found:
            # A private item of someone else's reads the same as none at all.
            raise error(404, "no_such_item", "No such item")
        return found

    def with_thread(found: dict, *, viewer: str = "", as_staff: bool = False) -> dict:
        found["entries"] = store.entries(found["id"], viewer=viewer, staff=as_staff)
        attachments = store.attachments(found["id"])
        # Their names are part of the report; their bytes are for the author and the team.
        found["attachments"] = [{"id": a["id"], "name": a["name"], "size": a["size"], "media_type": a["media_type"],
                                 "readable": bool(as_staff or found.get("own"))} for a in attachments]
        return found

    def page(offset: int, limit: int) -> tuple[int, int]:
        return max(0, offset), max(1, min(200, limit))

    def check_listing(kind: str, status: str) -> None:
        if kind and kind not in KINDS:
            raise error(400, "bad_kind", "The kind is one of " + ", ".join(KINDS))
        if status and status != "open" and not any(status in statuses for statuses in STATUSES.values()):
            raise error(400, "bad_status", "No item has that status")

    # ----- anyone -----
    @app.get("/healthz", response_class=PlainTextResponse)
    async def healthz() -> str:
        return "ok"

    @app.get("/v1/products")
    async def products() -> dict[str, Any]:
        rows = store.products()
        for row in rows:
            for hidden in ("internal", "retired", "assignee"):
                row.pop(hidden, None)
        return {"products": rows, "other": OTHER_PRODUCT}

    @app.get("/v1/kinds")
    async def kinds() -> dict[str, Any]:
        return {"kinds": [{"kind": k, "statuses": list(STATUSES[k]), "always_private": k == "inquiry"} for k in KINDS],
                "roadmap": list(ROADMAP_STATUSES), "closed": list(CLOSED_STATUSES)}

    @app.get("/v1/items")
    async def list_items(kind: str = "", product: str = "", status: str = "", q: str = "", sort: str = "top", offset: int = 0, limit: int = 50,
                         authorization: str | None = Header(default=None)) -> dict[str, Any]:
        check_listing(kind, status)
        who = await reader(authorization)
        offset, limit = page(offset, limit)
        items, total = store.list_items(viewer=who.id if who else "", kind=kind, product=product, status=status, query=q, sort=sort, offset=offset,
                                        limit=limit)
        return {"items": items, "total": total, "offset": offset}

    @app.get("/v1/items/similar")
    async def similar(title: str = "", kind: str = "") -> dict[str, Any]:
        check_listing(kind, "")
        return {"items": store.similar(title[:200], kind=kind)}

    @app.get("/v1/roadmap")
    async def roadmap(product: str = "") -> dict[str, Any]:
        out: dict[str, Any] = {}
        for status in ROADMAP_STATUSES:
            items, _total = store.list_items(product=product, status=status, sort="top" if status != "shipped" else "active", limit=100)
            out[status] = items
        return out

    @app.get("/v1/items/{item_id}")
    async def get_item(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await reader(authorization)
        viewer = who.id if who else ""
        found = item_or_404(item_id, viewer=viewer)
        if who:
            found["unread"] = store.unread(item_id, viewer)
        return with_thread(found, viewer=viewer)

    # ----- a signed-in person -----
    @app.get("/v1/me")
    async def me(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        return {"id": who.id, "name": who.name, "mail": store.person(who.id)["mail"]}

    @app.put("/v1/me/settings")
    async def my_settings(body: MySettings, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        store.set_mail(who.id, body.mail)
        return {"id": who.id, "name": who.name, "mail": body.mail}

    @app.post("/v1/items")
    async def add_item(body: ItemBody, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        if body.kind not in KINDS:
            raise error(400, "bad_kind", "The kind is one of " + ", ".join(KINDS))
        title = " ".join(body.title.split())
        if len(title) < 4:
            raise error(400, "title_too_short", "Say in a few words what this is about")
        product, product_other, component = check_product(body.kind, body.product, body.product_other, body.component, for_staff=False)
        if store.items_by(who.id, iso_before(3600)) >= settings.items_per_hour:
            raise error(429, "too_many", "That is a lot in one hour: come back a little later")
        # An inquiry is between the person and the team, always.
        private = True if body.kind == "inquiry" else body.private
        return store.add_item(kind=body.kind, product=product, product_other=product_other, component=component, title=title, body=body.body.strip(),
                              fields=clean_fields(body.fields), private=private, author_id=who.id, author_name=who.name,
                              language=language_tag(body.language))

    def own_items(who: Person, items: list[dict]) -> list[dict]:
        for found in items:
            found["unread"] = store.unread(found["id"], who.id)
        return items

    @app.get("/v1/me/items")
    async def my_items(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        items, total = store.list_items(viewer=who.id, mine=True, sort="active", limit=200)
        return {"items": own_items(who, items), "total": total, "unread": sum(i["unread"] for i in items)}

    @app.get("/v1/me/following")
    async def my_following(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        items = [found for found in (store.item(item_id, viewer=who.id) for item_id in store.followed(who.id)[:200]) if found and not found["own"]]
        return {"items": own_items(who, items), "total": len(items)}

    @app.post("/v1/items/{item_id}/comments")
    async def add_comment(item_id: int, body: CommentBody, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        item_or_404(item_id, viewer=who.id)
        if store.entries_by(who.id, iso_before(3600)) >= settings.comments_per_hour:
            raise error(429, "too_many", "That is a lot in one hour: come back a little later")
        entry = store.add_entry(item_id, kind="comment", author_id=who.id, author_name=who.name, staff=False, body=body.body.strip())
        store.mark_seen(item_id, who.id)
        return entry

    async def vote(item_id: int, authorization: str | None, on: bool) -> dict[str, Any]:
        who = await person(authorization)
        item_or_404(item_id, viewer=who.id)
        return {"votes": store.set_vote(item_id, who.id, on), "voted": on}

    @app.put("/v1/items/{item_id}/vote")
    async def vote_on(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        return await vote(item_id, authorization, True)

    @app.delete("/v1/items/{item_id}/vote")
    async def vote_off(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        return await vote(item_id, authorization, False)

    async def follow(item_id: int, authorization: str | None, on: bool) -> dict[str, Any]:
        who = await person(authorization)
        item_or_404(item_id, viewer=who.id)
        store.set_follow(item_id, who.id, on)
        return {"following": on}

    @app.put("/v1/items/{item_id}/follow")
    async def follow_on(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        return await follow(item_id, authorization, True)

    @app.delete("/v1/items/{item_id}/follow")
    async def follow_off(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        return await follow(item_id, authorization, False)

    @app.post("/v1/items/{item_id}/seen")
    async def seen(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        item_or_404(item_id, viewer=who.id)
        store.mark_seen(item_id, who.id)
        return {"unread": 0}

    # ----- attachments -----
    def attachment_path(sha256: str) -> Path:
        assert attachment_dir is not None
        return attachment_dir / sha256[:2] / sha256

    @app.post("/v1/items/{item_id}/attachments")
    async def add_attachment(item_id: int, request: Request, name: str = "", authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = await person(authorization)
        found = item_or_404(item_id, viewer=who.id)
        if not found["own"]:
            raise error(403, "not_yours", "Only the person who wrote an item attaches files to it")
        if attachment_dir is None:
            raise error(503, "no_attachments", "This service takes no attachments")
        # The name is shown, never opened: its last part, without what a path or a header could be made of.
        shown = re.sub(r"[\x00-\x1f\x7f\"<>|:*?\\/]", "_", name.replace("\\", "/").rsplit("/", 1)[-1]).strip(" .")[:120]
        if not shown:
            raise error(400, "name_required", "The file's name goes in ?name=")
        if len(store.attachments(item_id)) >= settings.max_attachments:
            raise error(400, "too_many_attachments", f"An item carries at most {settings.max_attachments} files")
        limit = settings.max_attachment_mb * 1024 * 1024
        data = bytearray()
        async for chunk in request.stream():
            data.extend(chunk)
            if len(data) > limit:
                raise error(413, "too_large", f"A file is at most {settings.max_attachment_mb} MB")
        if not data:
            raise error(400, "empty", "The file is empty")
        sha256 = hashlib.sha256(data).hexdigest()
        path = attachment_path(sha256)
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            partial = path.with_suffix(".part")
            partial.write_bytes(bytes(data))
            partial.replace(path)
        media_type = mimetypes.guess_type(shown)[0] or "application/octet-stream"
        return store.add_attachment(item_id, name=shown, media_type=media_type, size=len(data), sha256=sha256, author_id=who.id)

    def serve_attachment(item_id: int, attachment_id: int) -> FileResponse:
        attachment = store.attachment(attachment_id)
        if not attachment or attachment["item_id"] != item_id or attachment_dir is None or not attachment_path(attachment["sha256"]).exists():
            raise error(404, "no_such_attachment", "No such attachment")
        # Handed over as a download whatever it is: nothing a person uploaded is rendered by a browser from this origin.
        return FileResponse(attachment_path(attachment["sha256"]), media_type="application/octet-stream", filename=attachment["name"],
                            headers={"X-Content-Type-Options": "nosniff"})

    @app.get("/v1/items/{item_id}/attachments/{attachment_id}")
    async def get_attachment(item_id: int, attachment_id: int, authorization: str | None = Header(default=None)) -> FileResponse:
        token = bearer(authorization)
        is_staff = bool(settings.staff_token and token and hmac.compare_digest(token, settings.staff_token)) or bool(
            verify_session(settings.operator_session_secret, token))
        if not is_staff:
            who = await person(authorization)
            if not item_or_404(item_id, viewer=who.id)["own"]:
                raise error(403, "not_yours", "An attachment is read by the person who sent it and by the team")
        return serve_attachment(item_id, attachment_id)

    # ----- the team -----
    @app.get("/v1/admin/me")
    async def admin_me(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        return staff(authorization)

    @app.get("/v1/admin/items")
    async def admin_items(kind: str = "", product: str = "", status: str = "", assignee: str | None = None, q: str = "", sort: str = "new",
                          offset: int = 0, limit: int = 50, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization)
        check_listing(kind, status)
        offset, limit = page(offset, limit)
        items, total = store.list_items(staff=True, kind=kind, product=product, status=status, assignee=assignee, query=q, sort=sort, offset=offset,
                                        limit=limit)
        return {"items": items, "total": total, "offset": offset}

    @app.get("/v1/admin/items/{item_id}")
    async def admin_item(item_id: int, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization)
        return with_thread(item_or_404(item_id, as_staff=True), as_staff=True)

    def set_status(item_id: int, who: dict, status: str) -> None:
        store.update_item(item_id, status=status)
        store.add_entry(item_id, kind="status", author_id="staff:" + who["id"], author_name=who["name"], staff=True, body=status)

    @app.put("/v1/admin/items/{item_id}")
    async def admin_update(item_id: int, body: ItemUpdate, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = staff(authorization, writing=True)
        found = item_or_404(item_id, as_staff=True)
        changes: dict[str, Any] = {}
        kind = found["kind"]
        if body.kind is not None and body.kind != kind:
            if body.kind not in KINDS:
                raise error(400, "bad_kind", "The kind is one of " + ", ".join(KINDS))
            kind = changes["kind"] = body.kind
        status = body.status if body.status is not None else found["status"]
        if status not in STATUSES[kind]:
            if body.status is not None:
                raise error(400, "bad_status", f"A {kind} item is one of " + ", ".join(STATUSES[kind]))
            status = "new"   # the kind changed and the old status means nothing there
        if body.priority is not None:
            if body.priority not in PRIORITIES:
                raise error(400, "bad_priority", "The priority is one of low, normal, high, urgent, or empty")
            changes["priority"] = body.priority
        if body.assignee is not None:
            changes["assignee"] = body.assignee.strip()
        if body.release_target is not None:
            changes["release_target"] = body.release_target.strip()
        if body.title is not None:
            changes["title"] = " ".join(body.title.split())
        if body.product is not None or body.product_other is not None or body.component is not None or "kind" in changes:
            product, product_other, component = check_product(
                kind, body.product if body.product is not None else found["product"],
                body.product_other if body.product_other is not None else found["product_other"],
                body.component if body.component is not None else (found["component"] if body.product is None else ""), for_staff=True)
            changes.update(product=product, product_other=product_other, component=component)
        private = body.private if body.private is not None else found["private"]
        if kind == "inquiry":
            private = True
        if private != found["private"]:
            changes["private"] = int(private)
        if changes:
            store.update_item(item_id, **changes)
        if status != found["status"]:
            set_status(item_id, who, status)
        return with_thread(item_or_404(item_id, as_staff=True), as_staff=True)

    @app.post("/v1/admin/items/{item_id}/comments")
    async def admin_comment(item_id: int, body: StaffCommentBody, tasks: BackgroundTasks,
                            authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = staff(authorization, writing=True)
        found = item_or_404(item_id, as_staff=True)
        if body.status is not None and body.status not in STATUSES[found["kind"]]:
            raise error(400, "bad_status", f"A {found['kind']} item is one of " + ", ".join(STATUSES[found["kind"]]))
        entry = store.add_entry(item_id, kind="note" if body.internal else "comment", author_id="staff:" + who["id"], author_name=who["name"],
                                staff=True, body=body.body.strip())
        if body.status is not None and body.status != found["status"]:
            set_status(item_id, who, body.status)
        # The answer by mail too, in the sender's language - unless they turned that off.
        if send_mail and not body.internal:
            author = store.person(found["author_id"])
            if author["email"] and author["mail"]:
                subject, text = answer_mail(found, body.body, found.get("language") or "en")
                tasks.add_task(mail_quietly, author["email"], subject, text)
        return entry

    @app.post("/v1/admin/items/{item_id}/forward")
    async def admin_forward(item_id: int, body: ForwardBody, tasks: BackgroundTasks,
                            authorization: str | None = Header(default=None)) -> dict[str, Any]:
        """The item mailed to a colleague who answers its sender by email;
        it becomes "forwarded", with a note of where it went."""
        who = staff(authorization, writing=True)
        found = item_or_404(item_id, as_staff=True)
        to = body.to.strip()
        if not EMAIL.match(to):
            raise error(400, "bad_address", "That is not an email address")
        if not send_mail:
            raise error(503, "no_mail", "This service sends no mail: ULTRAFEEDBACK_SMTP_URL is not set")
        product = (store.product(found["product"]) or {}).get("name", "") or found["product_other"]
        sender = store.person(found["author_id"])["email"]   # "" until the sender's app has next asked the service anything
        subject, text = forward_mail(found, body.note, who["name"], product, bool(sender))
        tasks.add_task(mail_quietly, to, subject, text, sender)
        store.add_entry(item_id, kind="note", author_id="staff:" + who["id"], author_name=who["name"], staff=True,
                        body=f"Forwarded by email to {to}." + (" " + body.note.strip() if body.note.strip() else ""))
        if found["status"] != "forwarded":
            set_status(item_id, who, "forwarded")
        return item_or_404(item_id, as_staff=True)

    # ----- the standard replies -----
    @app.get("/v1/admin/replies")
    async def admin_replies(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization)
        return {"replies": store.replies()}

    @app.put("/v1/admin/replies/{reply_id}")
    async def admin_put_reply(reply_id: str, body: ReplyBody, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization, writing=True)
        if not REPLY_ID.match(reply_id):
            raise error(400, "bad_id", "A standard reply's id is lower-case letters, digits and hyphens")
        kinds = [k for k in KINDS if k in body.kinds]
        if len(kinds) != len(set(body.kinds)):
            raise error(400, "bad_kind", "The kind is one of " + ", ".join(KINDS))
        status = body.status.strip()
        if status and not all(status in STATUSES[k] for k in (kinds or KINDS)):
            raise error(400, "bad_status", "Not every kind this reply is for has that status")
        texts = None
        if body.texts is not None:
            texts = {}
            for tag, text in body.texts.items():
                if not language_tag(tag) or len(text) > 20000:
                    raise error(400, "bad_language", "A text's language is a tag such as de or pt-BR")
                if text.strip() and language_tag(tag) != "en":   # English is the body itself
                    texts[language_tag(tag)] = text.strip()
        return store.put_reply(reply_id, title=" ".join(body.title.split()), body=body.body.strip(), status=status, kinds=kinds,
                               position=body.position, texts=texts)

    @app.delete("/v1/admin/replies/{reply_id}")
    async def admin_delete_reply(reply_id: str, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization, writing=True)
        store.delete_reply(reply_id)
        return {"deleted": reply_id}

    @app.post("/v1/admin/items/{item_id}/merge")
    async def admin_merge(item_id: int, body: MergeBody, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        who = staff(authorization, writing=True)
        found = item_or_404(item_id, as_staff=True)
        target = item_or_404(body.into, as_staff=True)
        if target["id"] == found["id"] or target["status"] == "duplicate":
            raise error(400, "bad_merge", "An item is merged into another one that is not a duplicate itself")
        if "duplicate" not in STATUSES[found["kind"]] or target["private"] != found["private"]:
            raise error(400, "bad_merge", "An inquiry is not merged, and a private item not into a public one")
        store.merge(found["id"], target["id"])
        store.update_item(found["id"], duplicate_of=target["id"])
        set_status(found["id"], who, "duplicate")
        return with_thread(item_or_404(target["id"], as_staff=True), as_staff=True)

    @app.get("/v1/admin/products")
    async def admin_products(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization)
        return {"products": store.products(everything=True)}

    @app.put("/v1/admin/products/{product_id}")
    async def admin_put_product(product_id: str, body: ProductBody, authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization, writing=True)
        if not PRODUCT_ID.match(product_id):
            raise error(400, "bad_id", "A product's id is app.<name> or lib.<name>, in lower-case letters and digits")
        if body.kind not in PRODUCT_KINDS or product_id.startswith("app.") != (body.kind == "app"):
            raise error(400, "bad_kind", "An app.<name> is an app and a lib.<name> a library")
        components = [c.strip()[:120] for c in body.components if c.strip()]
        return store.put_product(product_id, name=body.name.strip(), kind=body.kind, description=body.description.strip(), icon=body.icon.strip(),
                                 internal=body.internal, retired=body.retired, components=components, assignee=body.assignee.strip())

    @app.get("/v1/admin/stats")
    async def admin_stats(authorization: str | None = Header(default=None)) -> dict[str, Any]:
        staff(authorization)
        return store.counts()

    return app
