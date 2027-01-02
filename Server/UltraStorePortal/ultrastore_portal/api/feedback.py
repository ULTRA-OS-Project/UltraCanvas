"""The feedback board as a JSON service, under <root>/feedback/ - what the
UltraFeedback application and UltraAdminSupport ask
(Apps/UltraFeedback/core/FeedbackClient.cpp; their default address is
https://store.ultraos.eu/feedback).

Anyone (the public board is read without signing in):
  GET  /v1/products                     the picker: every app, the framework and each library ({id, name, kind, description, icon, components})
  GET  /v1/kinds                        the kinds of item and the statuses each goes through
  GET  /v1/items[?kind=&product=&status=&q=&sort=top|new|active&offset=&limit=]   the public items -> {items, total}
  GET  /v1/items/similar?title=[&kind=] the public items a new title resembles: shown before a person writes the same again
  GET  /v1/items/{id}                   a public item with its thread and the names of its attachments
  POST /v1/help/answers {q, language?}  the standard replies that fit a question for the team: shown before it is sent -> {answers: [{id, text}]};
                                        a POST, so that what somebody has not sent yet stands in no web server's log
  GET  /v1/roadmap                      the public items planned, in progress and shipped -> {planned, in_progress, shipped}
  GET  /healthz
A signed-in person (Authorization: Bearer <access token of the account's sign-in>, identity/provider.py):
  GET  /v1/me                           {id, name, mail}: mail - whether the team's answers are mailed too
  PUT  /v1/me/settings                  {mail}
  POST /v1/items                        {kind, product, product_other?, component?, title, body, fields?, private?, language?} -> the item;
                                        of the kind support also {about?, continues?}
  GET  /v1/me/items                     their own items, the private ones too, each with `unread`; GET /v1/me/following the ones they follow
  GET  /v1/items/{id}                   as above, and their own private ones, with the private fields and `voted`, `following`
  POST /v1/items/{id}/comments          {body}
  PUT  /v1/items/{id}/vote, DELETE ...  -> {votes, voted}; PUT /v1/items/{id}/follow, DELETE ...
  POST /v1/items/{id}/seen              the item read: its unread count is nought again
  POST /v1/items/{id}/attachments?name= the file's bytes as the body (their own item only) -> the attachment
  GET  /v1/items/{id}/attachments/{aid} the bytes (the author and the team only: a screenshot shows a person's screen)
Help - the kind "support", a question to the team (feedback/conversations.py) - is always private, and no list, count or /v1/kinds
names it to an application that did not ask (?help=1, or kind=support): one from before it was there knows nothing of it. Such an
item carries `help`: {channel, about: {kind, id, title}, waiting_for_you, continues, solved_at}. `about` is what was picked -
"order:<id>", "storage", "account", "app:<id>", "decision:<what>:<id>" - and the person's own. A comment opens a solved one again for
30 days; then it is refused (409 solved_long_ago), and a new one names it (`continues`).
The team (Authorization: Bearer <an operator's session from POST <root>/v1/operators/signin, api/operators.py, or the staff token>;
          an auditor reads, the other roles write):
  GET  /v1/admin/me                     {id, name, role, permissions}
  GET  /v1/admin/items[?kind=&product=&status=&assignee=&or_nobody=1&q=&sort=&offset=&limit=]   every item, private ones included
  GET  /v1/admin/items/{id}             with the team's notes, the priority, the assignee, the author's account id
  PUT  /v1/admin/items/{id}             {status?, priority?, assignee?, assignee_was?, release_target?, kind?, product?, product_other?, component?, private?, title?}
  POST /v1/admin/items/{id}/comments    {body, internal?, status?}: an answer the person reads, or a note for the team
                                        (an answer is also mailed to the sender, in their language); `after` - the last
                                        entry that was read: 409 answered_meanwhile when somebody else wrote since
  POST /v1/admin/items/{id}/open        a conversation of Help is looked at -> {opened}: who else has it open, or {}
  POST /v1/admin/conversations          {account, title, body, about?}: the team writes first
  POST /v1/admin/items/{id}/forward     {to, note?}: the item mailed to a colleague, who answers the sender by
                                        email (Reply-To); it becomes "forwarded"
  POST /v1/admin/items/{id}/merge       {into}: a duplicate - its votes and followers go to the other item
  GET  /v1/admin/replies                the standard replies; PUT /v1/admin/replies/{id} {title, body, status?, kinds?, position?, texts?, shown?}, DELETE ...
  GET  /v1/admin/products               every product, the internal and the retired ones too
  PUT  /v1/admin/products/{id}          {name, kind, description?, icon?, internal?, retired?, components?, assignee?}
  GET  /v1/admin/stats
For the team `help` also says who is talking (`trust`: account, address, nothing), the proved address (who opens people reads it), who
has it open, since when it waits, and `closed` where the thing it is about is not theirs to open.

Errors are {"error", "error_description"} with a 4xx status, as everywhere
in the portal's JSON service.
"""

from __future__ import annotations

import hmac
import json
import mimetypes
import re
from typing import Any

from django.conf import settings
from django.contrib.auth import get_user_model
from django.core.exceptions import RequestDataTooBig
from django.db import transaction
from django.http import FileResponse, HttpResponse, JsonResponse
from django.http.response import HttpResponseBase
from django.views.decorators.csrf import csrf_exempt

from ..accounts import operators, shield
from ..feedback import conversations, mail, mailboxes, services
from ..feedback.constants import (CLOSED_STATUSES, FEEDBACK_KINDS, KINDS, MAX_FIELDS, MAX_FIELD_CHARS, OTHER_PRODUCT, PRIORITIES, PRIVATE_KINDS,
                                  PRODUCT_KINDS, ROADMAP_STATUSES, STATUSES, SUPPORT, TEAM_NAME, TEXT_CHARS)
from ..feedback.models import Attachment, Entry, Help, Item
from ..identity import provider

PRODUCT_ID = re.compile(r"^(app|lib)\.[a-z0-9][a-z0-9_-]{0,62}$")
REPLY_ID = re.compile(r"^[a-z0-9][a-z0-9-]{0,39}$")
FIELD_NAME = re.compile(r"^[a-z][a-z0-9_]{0,31}$")
LANGUAGE_TAG = re.compile(r"^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8}){0,2}$")
EMAIL = re.compile(r"^[^@\s<>,;]+@[^@\s<>,;]+\.[^@\s<>,;]+$")


class Refused(Exception):
    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


def _json(request, data: Any, status: int = 200) -> JsonResponse:
    response = JsonResponse(data, status=status, json_dumps_params={"ensure_ascii": False}, safe=False)
    response["Cache-Control"] = "no-store"
    # The board is public: any origin may read what is answered to nobody in particular.
    if request.method == "GET" and "Authorization" not in request.headers:
        response["Access-Control-Allow-Origin"] = "*"
    return response


def refusal(request, status: int, code: str, description: str):
    """A refusal as an answer. What `route` makes of a Refused - and what a
    function returns itself when what it wrote on the way has to stay (a try
    that is counted), which raising would take back."""
    response = _json(request, {"error": code, "error_description": description}, status)
    if status == 401:
        response["WWW-Authenticate"] = f'Bearer error="{code}"'
    return response


def route(**handlers):
    """One address: the function for each method it answers. A function
    returns what the answer carries (or a response of its own) and raises
    Refused; what it wrote is kept only when it did not - but for what it
    counted towards a limit, which stays."""
    @csrf_exempt
    def view(request, **kwargs):
        handler = handlers.get("GET" if request.method == "HEAD" else request.method)
        if handler is None:
            response = _json(request, {"error": "method_not_allowed", "error_description": "This address does not answer " + request.method}, 405)
            response["Allow"] = ", ".join(handlers)
            return response
        # A refused request writes nothing - except what it counted: a try
        # that was refused is a try (accounts/shield.py).
        with shield.remembering() as counted:
            try:
                with transaction.atomic():
                    out = handler(request, **kwargs)
            except Refused as refused:
                shield.again(counted)
                return refusal(request, refused.status, refused.code, refused.description)
        return out if isinstance(out, HttpResponseBase) else _json(request, out)
    return view


# ----- who is asking -----
def bearer(request) -> str:
    header = request.headers.get("Authorization", "")
    return header[7:].strip() if header.lower().startswith("bearer ") else ""


def person(request):
    """The signed-in account, or 401."""
    token = bearer(request)
    if not token:
        raise Refused(401, "sign_in_required", "Sign in with your UltraAccount to do this")
    user = provider.person_of(token)
    if user is None:
        raise Refused(401, "invalid_token", "This machine is signed out: sign in with UltraAccount again")
    if not user.email_verified:
        raise Refused(403, "email_not_verified", "Verify your email address in UltraAccount first")
    return user


def reader(request):
    """The person when a token came with the request, nobody without one:
    the board is read by anyone."""
    return person(request) if bearer(request) else None


def team(request) -> dict | None:
    """Who of the team a token is, or None: an operator signed in at the
    portal (accounts/operators.py; the role is the account's, read now), or
    the staff token, which is an admin with no person behind it."""
    token = bearer(request)
    if settings.FEEDBACK_STAFF_TOKEN and token and hmac.compare_digest(token.encode(), settings.FEEDBACK_STAFF_TOKEN.encode()):
        return {"id": "", "name": TEAM_NAME, "role": "admin", "permissions": ["feedback.answer", "feedback.read"]}
    operator = operators.operator_of(token)
    if operator is None:
        return None
    # The name is read by whoever the answer goes to: never the address.
    return {"id": str(operator.pk), "name": operator.shown_to_people or TEAM_NAME, "role": operator.role, "permissions": sorted(operator.permissions)}


def staff(request, *, writing: bool = False) -> dict:
    who = team(request)
    if who is None:
        raise Refused(401, "unauthorized", "The staff token is missing or wrong, or the session is over: sign in again")
    if "feedback.read" not in who["permissions"]:
        raise Refused(403, "forbidden", f"The role {who['role']} does not open the conversations")
    if writing and "feedback.answer" not in who["permissions"]:
        raise Refused(403, "forbidden", f"The role {who['role']} reads the feedback and changes nothing")
    return who


# ----- what was sent -----
def body_of(request) -> dict:
    try:
        data = json.loads(request.body or b"{}")
    except RequestDataTooBig:
        raise Refused(413, "too_large", "The request is too large") from None
    except ValueError:
        data = None
    if not isinstance(data, dict):
        raise Refused(400, "bad_request", "The body is a JSON object")
    return data


def optional_text(body: dict, name: str, max_length: int, min_length: int = 0) -> str | None:
    """A text of the body, or None when it was not sent."""
    value = body.get(name)
    if value is None:
        return None
    if not isinstance(value, str) or not min_length <= len(value) <= max_length or "\0" in value:
        raise Refused(400, "bad_request", f"{name} is a text of {min_length} to {max_length} characters" if min_length
                      else f"{name} is a text of at most {max_length} characters")
    return value


def text(body: dict, name: str, max_length: int, min_length: int = 0) -> str:
    value = optional_text(body, name, max_length, min_length)
    if value is None:
        if min_length:
            raise Refused(400, "bad_request", f"{name} is missing")
        return ""
    return value


def optional_flag(body: dict, name: str) -> bool | None:
    value = body.get(name)
    if value is not None and not isinstance(value, bool):
        raise Refused(400, "bad_request", f"{name} is true or false")
    return value


def texts_of(body: dict, name: str, most: int) -> list[str]:
    value = body.get(name, [])
    if not isinstance(value, list) or len(value) > most or not all(isinstance(v, str) for v in value):
        raise Refused(400, "bad_request", f"{name} is a list of at most {most} texts")
    return value


def text_map(body: dict, name: str) -> dict[str, str] | None:
    value = body.get(name)
    if value is None:
        return None
    if not isinstance(value, dict) or not all(isinstance(k, str) and isinstance(v, str) for k, v in value.items()):
        raise Refused(400, "bad_request", f"{name} is an object of texts")
    return value


def whole(value: Any, name: str) -> int:
    if isinstance(value, bool) or not isinstance(value, (int, str)):
        raise Refused(400, "bad_request", f"{name} is a number")
    try:
        return int(value)
    except ValueError:
        raise Refused(400, "bad_request", f"{name} is a number") from None


def page(request) -> tuple[int, int]:
    return max(0, whole(request.GET.get("offset", "0"), "offset")), max(1, min(200, whole(request.GET.get("limit", "50"), "limit")))


def language_tag(tag: str) -> str:
    """A language tag as it is kept, or "" for what is none."""
    tag = tag.strip().replace("_", "-")
    return tag if LANGUAGE_TAG.match(tag) else ""


# ----- checks -----
def clean_fields(fields: dict[str, str]) -> dict[str, str]:
    if len(fields) > MAX_FIELDS:
        raise Refused(400, "too_many_fields", f"A form has at most {MAX_FIELDS} fields")
    out: dict[str, str] = {}
    for name, value in fields.items():
        if not FIELD_NAME.match(name):
            raise Refused(400, "bad_field", f"{name!r} is not a field name")
        if len(value) > MAX_FIELD_CHARS:
            raise Refused(400, "field_too_long", f"The field {name} is longer than {MAX_FIELD_CHARS} characters")
        if value.strip():
            out[name] = value.strip()
    return out


def check_product(kind: str, product: str, product_other: str, component: str, *, for_staff: bool) -> tuple[str, str, str]:
    """(product, product_other, component) as they are stored. An error
    report and a feature wish name what they are about; a proposal and an
    inquiry may leave it open."""
    product, product_other, component = product.strip(), product_other.strip(), component.strip()
    if not product:
        if kind in ("error", "feature"):
            raise Refused(400, "product_required", "Choose the app or library this is about, or Other")
        return "", "", ""
    if product == OTHER_PRODUCT:
        if not product_other:
            raise Refused(400, "product_other_required", "Name the app, library or service this is about")
        return OTHER_PRODUCT, product_other, ""
    known = services.product(product)
    if not known or ((known["internal"] or known["retired"]) and not for_staff):
        raise Refused(400, "no_such_product", "That app or library is not on the list: choose Other and name it")
    if component and component not in known["components"]:
        raise Refused(400, "no_such_component", f"{known['name']} has no part called {component!r}")
    return product, "", component


def check_kind(kind: str) -> None:
    if kind not in KINDS:
        raise Refused(400, "bad_kind", "The kind is one of " + ", ".join(KINDS))


def help_too(request) -> bool:
    """Whether the application knows the conversations of Help."""
    return request.GET.get("help", "") == "1"


def of_conversation(work):
    """What a conversation refuses, as this service says it."""
    try:
        return work()
    except conversations.Refused as refused:
        raise Refused(refused.status, refused.code, str(refused)) from None


def check_listing(kind: str, status: str) -> None:
    if kind:
        check_kind(kind)
    if status and status != "open" and not any(status in statuses for statuses in STATUSES.values()):
        raise Refused(400, "bad_status", "No item has that status")


def check_status(kind: str, status: str) -> None:
    if status not in STATUSES[kind]:
        raise Refused(400, "bad_status", f"A {kind} item is one of " + ", ".join(STATUSES[kind]))


def item_or_404(item_id: int, *, viewer=None, as_staff: bool = False) -> Item:
    found = services.readable(item_id, viewer=viewer, staff=as_staff)
    if found is None:
        # A private item of someone else's reads the same as none at all.
        raise Refused(404, "no_such_item", "No such item")
    return found


def with_thread(found: Item, *, viewer=None, as_staff: bool = False, who: dict | None = None) -> dict:
    out = services.item_object(found, viewer=viewer, staff=as_staff)
    if found.kind == SUPPORT:
        out["help"] = conversations.describe(found, who=who if as_staff else None)
    out["entries"] = services.entries(found, viewer=viewer, staff=as_staff)
    out["attachments"] = services.attachments(found, readable_by_asker=bool(as_staff or out["own"]))
    return out


def too_many() -> Refused:
    return Refused(429, "too_many", "That is a lot in one hour: come back a little later")


# ----- anyone -----
def healthz(request):
    return HttpResponse("ok", content_type="text/plain; charset=utf-8")


def products(request):
    rows = services.products()
    for row in rows:
        for hidden in ("internal", "retired", "assignee"):
            row.pop(hidden, None)
    return {"products": rows, "other": OTHER_PRODUCT}


def kinds(request):
    return {"kinds": [{"kind": k, "statuses": list(STATUSES[k]), "always_private": k in PRIVATE_KINDS} for k in (KINDS if help_too(request) else FEEDBACK_KINDS)],
            "roadmap": list(ROADMAP_STATUSES), "closed": list(CLOSED_STATUSES)}


def list_items(request):
    kind, status = request.GET.get("kind", ""), request.GET.get("status", "")
    check_listing(kind, status)
    who = reader(request)
    offset, limit = page(request)
    items, total = services.list_items(viewer=who, kind=kind, product=request.GET.get("product", ""), status=status, query=request.GET.get("q", ""),
                                       sort=request.GET.get("sort", "top"), offset=offset, limit=limit)
    return {"items": items, "total": total, "offset": offset}


def similar(request):
    kind = request.GET.get("kind", "")
    check_listing(kind, "")
    return {"items": services.similar(request.GET.get("title", "")[:200], kind=kind)}


def help_answers(request):
    body = body_of(request)
    return {"answers": conversations.fitting(text(body, "q", TEXT_CHARS)[:400], language_tag(text(body, "language", 16)))}


def roadmap(request):
    out: dict[str, Any] = {}
    for status in ROADMAP_STATUSES:
        out[status], _total = services.list_items(product=request.GET.get("product", ""), status=status,
                                                  sort="top" if status != "shipped" else "active", limit=100)
    return out


def get_item(request, item_id: int):
    who = reader(request)
    found = item_or_404(item_id, viewer=who)
    out = with_thread(found, viewer=who)
    if who is not None:
        out["unread"] = services.unread(found, who)
    return out


# ----- a signed-in person -----
def me(request):
    who = person(request)
    return {"id": str(who.pk), "name": services.shown_name(who), "mail": services.wants_mail(who)}


def my_settings(request):
    who = person(request)
    on = optional_flag(body_of(request), "mail")
    if on is None:
        raise Refused(400, "bad_request", "mail is missing")
    services.set_mail(who, on)
    return {"id": str(who.pk), "name": services.shown_name(who), "mail": on}


def add_item(request):
    who = person(request)
    body = body_of(request)
    kind = text(body, "kind", 16)
    check_kind(kind)
    title = " ".join(text(body, "title", 200, 1).split())
    if len(title) < 4:
        raise Refused(400, "title_too_short", "Say in a few words what this is about")
    product, product_other, component = check_product(kind, text(body, "product", 80), text(body, "product_other", 120), text(body, "component", 120),
                                                      for_staff=False)
    fields = clean_fields(text_map(body, "fields") or {})
    if services.items_by(who, 3600) >= settings.FEEDBACK_ITEMS_PER_HOUR:
        raise too_many()
    if kind == SUPPORT:
        made = of_conversation(lambda: conversations.begin(
            title=title, body=text(body, "body", TEXT_CHARS, 1).strip(), author=who, about=text(body, "about", 200), language=language_tag(text(body, "language", 16)),
            fields=fields, product=product, product_other=product_other, component=component, continues=whole(body.get("continues") or 0, "continues")))
        return with_thread(made, viewer=who)
    # An inquiry is between the person and the team, always.
    private = kind in PRIVATE_KINDS or bool(optional_flag(body, "private"))
    return services.add_item(kind=kind, product=product, product_other=product_other, component=component, title=title,
                             body=text(body, "body", TEXT_CHARS).strip(), fields=fields, private=private, author=who,
                             language=language_tag(text(body, "language", 16)))


def _with_unread(who, items: list[dict]) -> list[dict]:
    counts = services.unread_of([found["id"] for found in items], who)
    for found in items:
        found["unread"] = counts.get(found["id"], 0)
    return items


def my_items(request):
    who = person(request)
    items, total = services.list_items(viewer=who, mine=True, sort="active", limit=200, help_too=help_too(request))
    _with_unread(who, items)
    return {"items": items, "total": total, "unread": sum(i["unread"] for i in items)}


def my_following(request):
    who = person(request)
    rows = services.followed(who)
    marks = services._marks(who, [r.pk for r in rows])
    items = _with_unread(who, [services.item_object(r, viewer=who, marks=marks) for r in rows])
    return {"items": items, "total": len(items)}


def add_comment(request, item_id: int):
    who = person(request)
    found = item_or_404(item_id, viewer=who)
    said = text(body_of(request), "body", TEXT_CHARS, 1)
    if services.comments_by(who, 3600) >= settings.FEEDBACK_COMMENTS_PER_HOUR:
        raise too_many()
    if found.kind == SUPPORT:
        entry = of_conversation(lambda: conversations.answer(found, body=said.strip(), author=who))
    else:
        entry = services.add_entry(found, kind=Entry.COMMENT, author=who, author_name=services.shown_name(who), staff=False, body=said.strip())
    services.mark_seen(found, who)
    return entry


def _vote(on: bool):
    def vote(request, item_id: int):
        who = person(request)
        found = item_or_404(item_id, viewer=who)
        if found.kind == SUPPORT:
            raise Refused(400, "no_votes", "Nobody votes for a question to the team")
        return {"votes": services.set_vote(found, who, on), "voted": on}
    return vote


def _follow(on: bool):
    def follow(request, item_id: int):
        who = person(request)
        services.set_follow(item_or_404(item_id, viewer=who), who, on)
        return {"following": on}
    return follow


def seen(request, item_id: int):
    who = person(request)
    services.mark_seen(item_or_404(item_id, viewer=who), who)
    return {"unread": 0}


# ----- attachments -----
def add_attachment(request, item_id: int):
    who = person(request)
    found = item_or_404(item_id, viewer=who)
    if found.author_id != who.pk:
        raise Refused(403, "not_yours", "Only the person who wrote an item attaches files to it")
    shown = services.file_name(request.GET.get("name", ""))
    if not shown:
        raise Refused(400, "name_required", "The file's name goes in ?name=")
    if found.attachments.count() >= settings.FEEDBACK_MAX_ATTACHMENTS:
        raise Refused(400, "too_many_attachments", f"An item carries at most {settings.FEEDBACK_MAX_ATTACHMENTS} files")
    # The bytes are the body as it comes, not a form: read from the request
    # itself, which the limit on a form's size (DATA_UPLOAD_MAX_MEMORY_SIZE) does not count.
    limit = settings.FEEDBACK_MAX_ATTACHMENT_MB * 1024 * 1024
    too_large = Refused(413, "too_large", f"A file is at most {settings.FEEDBACK_MAX_ATTACHMENT_MB} MB")
    try:
        declared = int(request.META.get("CONTENT_LENGTH") or 0)
    except ValueError:
        declared = 0
    if declared > limit:
        raise too_large
    data = bytearray()
    while chunk := request.read(64 * 1024):
        data.extend(chunk)
        if len(data) > limit:
            raise too_large
    if not data:
        raise Refused(400, "empty", "The file is empty")
    media_type = mimetypes.guess_type(shown)[0] or "application/octet-stream"
    return services.add_attachment(found, name=shown, media_type=media_type, data=bytes(data), author=who)


def get_attachment(request, item_id: int, attachment_id: int):
    if team(request) is not None:
        staff(request)   # one whose role opens the conversations
    else:
        who = person(request)
        if item_or_404(item_id, viewer=who).author_id != who.pk:
            raise Refused(403, "not_yours", "An attachment is read by the person who sent it and by the team")
    attachment = Attachment.objects.filter(pk=attachment_id, item_id=item_id).first()
    path = services.attachment_path(attachment.sha256) if attachment else None
    if path is None or not path.exists():
        raise Refused(404, "no_such_attachment", "No such attachment")
    # Handed over as a download whatever it is: nothing a person uploaded is rendered by a browser from this origin.
    response = FileResponse(path.open("rb"), as_attachment=True, filename=attachment.name, content_type="application/octet-stream")
    response["X-Content-Type-Options"] = "nosniff"
    response["Cache-Control"] = "no-store"
    return response


# ----- the team -----
def admin_me(request):
    return {**staff(request), "mailboxes": mailboxes.listed()}


def admin_items(request):
    who = staff(request)
    kind, status = request.GET.get("kind", ""), request.GET.get("status", "")
    check_listing(kind, status)
    offset, limit = page(request)
    items, total = services.list_items(staff=True, kind=kind, product=request.GET.get("product", ""), status=status,
                                       assignee=request.GET.get("assignee"), or_nobody=request.GET.get("or_nobody") == "1", query=request.GET.get("q", ""), sort=request.GET.get("sort", "new"),
                                       offset=offset, limit=limit, help_too=help_too(request), mailbox=request.GET.get("mailbox", "")[:16])
    beside = {row.pk: row for row in Item.objects.filter(pk__in=[i["id"] for i in items], kind=SUPPORT).select_related("help", "author")}
    titles = conversations.titles_of(row.help for row in beside.values())
    for found in items:
        if found["id"] in beside:
            found["help"] = conversations.describe(beside[found["id"]], who=who, titles=titles)
    return {"items": items, "total": total, "offset": offset}


def admin_item(request, item_id: int):
    who = staff(request)
    return with_thread(item_or_404(item_id, as_staff=True), as_staff=True, who=who)


def admin_open(request, item_id: int):
    """Somebody who may answer looks at a conversation: the others are told."""
    who = staff(request, writing=True)
    found = item_or_404(item_id, as_staff=True)
    return {"opened": conversations.open_for(found, who) if found.kind == SUPPORT else {}}


def admin_begin(request):
    """The team writes first, to an account it has open: who opens people."""
    who = staff(request, writing=True)
    if "people.read" not in who["permissions"]:
        raise Refused(403, "forbidden", f"The role {who['role']} writes to nobody who did not write first")
    body = body_of(request)
    author = get_user_model().objects.filter(pk=whole(body.get("account"), "account"), is_active=True, email_verified=True).first()
    if author is None:
        raise Refused(404, "no_such_account", "No such account")
    title = " ".join(text(body, "title", 200, 4).split())
    made = of_conversation(lambda: conversations.begin_by_team(who=who, author=author, title=title, body=text(body, "body", TEXT_CHARS, 1).strip(),
                                                               about=text(body, "about", 200)))
    return with_thread(made, as_staff=True, who=who)


def admin_update(request, item_id: int):
    who = staff(request, writing=True)
    found = item_or_404(item_id, as_staff=True)
    body = body_of(request)
    sent = {name: optional_text(body, name, most, least) for name, most, least in (
        ("status", 16, 0), ("priority", 16, 0), ("assignee", 120, 0), ("release_target", 40, 0), ("kind", 16, 0), ("product", 80, 0),
        ("product_other", 120, 0), ("component", 120, 0), ("title", 200, 1))}
    changes: dict[str, Any] = {}
    kind = found.kind
    if sent["kind"] is not None and sent["kind"] != kind:
        check_kind(sent["kind"])
        if SUPPORT in (kind, sent["kind"]):   # what somebody told the team alone never becomes anything else, nor the other way round
            raise Refused(400, "bad_kind", "A conversation of Help stays one, and nothing else becomes one")
        kind = changes["kind"] = sent["kind"]
    status = sent["status"] if sent["status"] is not None else found.status
    if status not in STATUSES[kind]:
        if sent["status"] is not None:
            check_status(kind, status)
        status = "new"   # the kind changed and the old status means nothing there
    if sent["priority"] is not None:
        if sent["priority"] not in PRIORITIES:
            raise Refused(400, "bad_priority", "The priority is one of low, normal, high, urgent, or empty")
        changes["priority"] = sent["priority"]
    if sent["assignee"] is not None:
        changes["assignee"] = sent["assignee"].strip()
        # `assignee_was`: who had it when the writer read it. A colleague who took it since keeps it until that was read.
        was = optional_text(body, "assignee_was", 120)
        if was is not None and found.assignee and found.assignee not in (was.strip(), changes["assignee"]):
            raise Refused(409, "assigned_meanwhile", f"{found.assignee} has this now: read it again first")
    if sent["release_target"] is not None:
        changes["release_target"] = sent["release_target"].strip()
    if sent["title"] is not None:
        changes["title"] = " ".join(sent["title"].split())
    if sent["product"] is not None or sent["product_other"] is not None or sent["component"] is not None or "kind" in changes:
        product, product_other, component = check_product(
            kind, sent["product"] if sent["product"] is not None else found.product,
            sent["product_other"] if sent["product_other"] is not None else found.product_other,
            sent["component"] if sent["component"] is not None else (found.component if sent["product"] is None else ""), for_staff=True)
        changes.update(product=product, product_other=product_other, component=component)
    private = optional_flag(body, "private")
    private = found.private if private is None else private
    if kind in PRIVATE_KINDS:
        private = True
    if private != found.private:
        changes["private"] = private
    services.update_item(found, **changes)
    if status != found.status:
        services.set_status(found, who, status)
    return with_thread(found, as_staff=True, who=who)


def admin_comment(request, item_id: int):
    who = staff(request, writing=True)
    found = item_or_404(item_id, as_staff=True)
    body = body_of(request)
    said, internal, status = text(body, "body", TEXT_CHARS, 1), bool(optional_flag(body, "internal")), optional_text(body, "status", 16)
    # The status the item takes with the answer (a standard reply sets one).
    if status is not None:
        check_status(found.kind, status)
    if found.kind == SUPPORT and not internal and found.help.channel == Help.MAIL and not mail.configured():
        raise Refused(503, "no_mail", "This question came by mail, and this service sends none: ULTRASTORE_PORTAL_SMTP_URL is not set")
    # `after`: the last entry the writer has read. Somebody else's answer since then is read first.
    if not internal and body.get("after") is not None:
        Item.objects.select_for_update().get(pk=found.pk)   # two at the same moment: one after the other
        newer = found.entries.filter(pk__gt=whole(body["after"], "after"), kind=Entry.COMMENT).exclude(staff=True, operator=who["id"]).first()
        if newer is not None:
            raise Refused(409, "answered_meanwhile", f"{newer.author_name} wrote here meanwhile: read it first")
    entry = services.add_entry(found, kind=Entry.NOTE if internal else Entry.COMMENT, author_name=who["name"], staff=True, body=said.strip(),
                               operator=who["id"])
    # Somebody who was answered does not read "New" on their question; the
    # answer says enough, a line about the status beside it is not written.
    if status is None and found.kind == SUPPORT and not internal and found.status == "new":
        services.update_item(found, status="in_progress")
    if status is not None and status != found.status:
        services.set_status(found, who, status)
    if found.kind == SUPPORT:
        if not internal:
            conversations.answered(found)
            conversations.tell(found, said)
        return entry
    # The answer by mail too, in the sender's language - unless they turned that off.
    author = found.author
    if mail.configured() and not internal and author is not None and author.is_active and services.wants_mail(author):
        subject, words = mail.answer_mail({"id": found.pk, "title": found.title}, said, found.language or "en")
        mail.send_after_commit(author.email, subject, words)
    return entry


def admin_forward(request, item_id: int):
    """The item mailed to a colleague who answers its sender by email; it
    becomes "forwarded", with a note of where it went."""
    who = staff(request, writing=True)
    found = item_or_404(item_id, as_staff=True)
    body = body_of(request)
    to, note = text(body, "to", 254, 3).strip(), text(body, "note", 4000)
    if not EMAIL.match(to):
        raise Refused(400, "bad_address", "That is not an email address")
    if found.kind == SUPPORT:
        raise Refused(400, "not_forwarded", "A conversation of Help is not mailed on: give it to a colleague here")
    if not mail.configured():
        raise Refused(503, "no_mail", "This service sends no mail: ULTRASTORE_PORTAL_SMTP_URL is not set")
    about = (services.product(found.product) or {}).get("name", "") or found.product_other
    author = found.author
    sender = author.email if author is not None and not author.erased_at else ""
    subject, words = mail.forward_mail(services.item_object(found, staff=True), note, who["name"], about, bool(sender))
    mail.send_after_commit(to, subject, words, sender)
    services.add_entry(found, kind=Entry.NOTE, author_name=who["name"], staff=True, operator=who["id"],
                       body=f"Forwarded by email to {to}." + (" " + note.strip() if note.strip() else ""))
    if found.status != "forwarded":
        services.set_status(found, who, "forwarded")
    return services.item_object(found, staff=True)


def admin_merge(request, item_id: int):
    who = staff(request, writing=True)
    found = item_or_404(item_id, as_staff=True)
    target = item_or_404(whole(body_of(request).get("into"), "into"), as_staff=True)
    if target.pk == found.pk or target.status == "duplicate":
        raise Refused(400, "bad_merge", "An item is merged into another one that is not a duplicate itself")
    if "duplicate" not in STATUSES[found.kind] or "duplicate" not in STATUSES[target.kind] or target.private != found.private:
        raise Refused(400, "bad_merge", "An inquiry is not merged, and a private item not into a public one")
    services.merge(found, target)
    services.update_item(found, duplicate_of=target)
    services.set_status(found, who, "duplicate")
    return with_thread(target, as_staff=True, who=who)


# ----- the standard replies -----
def admin_replies(request):
    staff(request)
    return {"replies": services.replies(help_too=help_too(request))}


def admin_put_reply(request, reply_id: str):
    staff(request, writing=True)
    if not REPLY_ID.match(reply_id):
        raise Refused(400, "bad_id", "A standard reply's id is lower-case letters, digits and hyphens")
    body = body_of(request)
    title, said, status = text(body, "title", 120, 1), text(body, "body", TEXT_CHARS, 1), text(body, "status", 16).strip()
    sent_kinds = texts_of(body, "kinds", 8)
    reply_kinds = [k for k in KINDS if k in sent_kinds]
    for kind in sent_kinds:
        check_kind(kind)
    if status and not all(status in STATUSES[k] for k in (reply_kinds or FEEDBACK_KINDS)):
        raise Refused(400, "bad_status", "Not every kind this reply is for has that status")
    position = body.get("position")
    sent_texts, texts = text_map(body, "texts"), None   # the text in other languages, by language tag; None keeps them
    if sent_texts is not None:
        texts = {}
        for tag, words in sent_texts.items():
            if not language_tag(tag) or len(words) > TEXT_CHARS:
                raise Refused(400, "bad_language", "A text's language is a tag such as de or pt-BR")
            if words.strip() and language_tag(tag) != "en":   # English is the body itself
                texts[language_tag(tag)] = words.strip()
    shown = optional_flag(body, "shown")
    if shown and any(re.search(r"\{\w+\}", words) for words in (said, *(texts or {}).values())):
        raise Refused(400, "bad_text", "A reply that is shown before anybody asks has no {name} to fill in")
    return services.put_reply(reply_id, title=" ".join(title.split()), body=said.strip(), status=status, kinds=reply_kinds,
                              position=None if position is None else whole(position, "position"), texts=texts, shown=shown)


def admin_delete_reply(request, reply_id: str):
    staff(request, writing=True)
    services.delete_reply(reply_id)
    return {"deleted": reply_id}


def admin_products(request):
    staff(request)
    return {"products": services.products(everything=True)}


def admin_put_product(request, product_id: str):
    staff(request, writing=True)
    if not PRODUCT_ID.match(product_id):
        raise Refused(400, "bad_id", "A product's id is app.<name> or lib.<name>, in lower-case letters and digits")
    body = body_of(request)
    kind = text(body, "kind", 16)
    if kind not in PRODUCT_KINDS or product_id.startswith("app.") != (kind == "app"):
        raise Refused(400, "bad_kind", "An app.<name> is an app and a lib.<name> a library")
    components = [c.strip()[:120] for c in texts_of(body, "components", 60) if c.strip()]
    return services.put_product(product_id, name=text(body, "name", 120, 1).strip(), kind=kind, description=text(body, "description", 300).strip(),
                                icon=text(body, "icon", 80).strip(), internal=bool(optional_flag(body, "internal")),
                                retired=bool(optional_flag(body, "retired")), components=components, assignee=text(body, "assignee", 120).strip())


def admin_stats(request):
    staff(request)
    return services.counts(help_too=help_too(request))


vote_on, vote_off = _vote(True), _vote(False)
follow_on, follow_off = _follow(True), _follow(False)
