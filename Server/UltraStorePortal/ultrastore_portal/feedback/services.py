"""What the feedback board does with its records: the products and the
standard replies it starts with, an item as each reader may see it, the
lists, the thread, the votes, what is unread, a duplicate merged, the
attachments' files, and the team's numbers. The JSON service
(api/feedback.py) checks who is asking and what they sent; everything it
answers is built here.

`viewer` is the signed-in account (or None: nobody in particular), `staff`
whether the team is asking.
"""

from __future__ import annotations

import datetime as dt
import hashlib
import re
from pathlib import Path
from typing import Any

from django.conf import settings
from django.db import transaction
from django.db.models import Case, Count, F, IntegerField, Max, Q, Value, When
from django.utils import timezone
from django.utils.crypto import salted_hmac

from ..store.models import Setting
from .constants import CLOSED_STATUSES, PRIVATE_FIELDS, PRODUCT_KINDS, SEED_HELP_REPLIES, SEED_REPLIES, SUPPORT, seed_products, texts_of
from .models import Attachment, Entry, Follow, Help, Item, Preference, Product, Reply, Seen, Vote

FORMER_NAME = "Former user"


def iso(when: dt.datetime | None) -> str:
    """A moment as the service writes it: UTC, to the second."""
    return when.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if when else ""


def shown_name(user) -> str:
    """What others read beside a person's words: the name they gave the
    account, never the email address or a part of it."""
    name = (user.name or "").strip()
    if name:
        return name[:80]
    return "User " + salted_hmac("ultrastore-portal.feedback.name", str(user.pk)).hexdigest()[-4:].upper()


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


# ----- what the board starts with -----
@transaction.atomic
def seed() -> None:
    """After every migrate (apps.py), so with every start of the service:
    a product of the seed list the database does not have yet is added, and
    one it has is left as the team last set it. The standard replies once:
    one the team removed stays removed."""
    have = set(Product.objects.values_list("product_id", flat=True))
    for p in seed_products():
        if p["id"] not in have:
            put_product(p["id"], name=p["name"], kind=p["kind"], description=p.get("description", ""), icon=p.get("icon", ""),
                        internal=bool(p.get("internal")), retired=False, components=list(p.get("components", [])))
    _flag, made = Setting.objects.get_or_create(key="feedback_replies_seeded", defaults={"value": "1"})
    if made:
        for position, r in enumerate(SEED_REPLIES):
            put_reply(r["id"], title=r["title"], body=r["body"], status=r["status"], kinds=list(r["kinds"]), position=position * 10,
                      texts=texts_of(r["id"]))
    _flag, made = Setting.objects.get_or_create(key="feedback_help_replies_seeded", defaults={"value": "1"})
    if made:
        for position, r in enumerate(SEED_HELP_REPLIES):
            put_reply(r["id"], title=r["title"], body=r["body"], status=r["status"], kinds=list(r["kinds"]), position=1000 + position * 10,
                      texts=texts_of(r["id"]), shown=r.get("shown", False))


# ----- the people -----
def wants_mail(user) -> bool:
    row = Preference.objects.filter(user=user).first() if user is not None else None
    return row.mail if row else True


def set_mail(user, on: bool) -> None:
    Preference.objects.update_or_create(user=user, defaults={"mail": bool(on)})


def account_erased(user) -> None:
    """An erased account (accounts/closure.py): what the person wrote on the
    board stays, with nobody's name on it; how to reach them, which a form
    may have asked for, goes; so does what they chose here. Their
    conversations with the team are nobody else's: those are emptied."""
    from ..accounts import addresses
    from . import conversations

    theirs = Help.objects.filter(Q(item__author=user) | Q(item__author=None, email=user.email), emptied_at=None).select_related("item")
    for row in theirs:   # those written signed out with the same address too
        if row.item.author_id == user.pk or addresses.same(row.email, user.email):
            conversations.empty(row)
    Preference.objects.filter(user=user).delete()
    for item in Item.objects.filter(author=user):
        item.author_name = FORMER_NAME
        item.fields = {k: v for k, v in item.fields.items() if k != "contact"}
        item.save(update_fields=["author_name", "fields"])
    Entry.objects.filter(author=user).update(author_name=FORMER_NAME)


# ----- the standard replies -----
def reply_object(row: Reply) -> dict:
    return {"id": row.reply_id, "title": row.title, "body": row.body, "status": row.status, "kinds": list(row.kinds or []),
            "position": row.position, "texts": dict(row.texts or {}), "shown": row.shown}


def replies(*, help_too: bool = False) -> list[dict]:
    rows = [reply_object(r) for r in Reply.objects.all() if help_too or r.kinds != [SUPPORT]]
    rows.sort(key=lambda r: (r["position"], r["title"].lower()))
    return rows


def put_reply(reply_id: str, *, title: str, body: str, status: str = "", kinds: list[str] | None = None, position: int | None = None,
              texts: dict[str, str] | None = None, shown: bool | None = None) -> dict:
    """`texts` None keeps the other languages a reply has; `position` None
    keeps its place, or puts a new one last; `shown` None leaves it as it is."""
    row = Reply.objects.filter(reply_id=reply_id).first()
    if texts is None:
        texts = dict(row.texts) if row else {}
    if position is None:
        position = row.position if row else (Reply.objects.aggregate(last=Max("position"))["last"] or 0) + 10
    row = row or Reply(reply_id=reply_id)
    row.shown = row.shown if shown is None else shown
    row.title, row.body, row.status, row.kinds, row.position, row.texts = title, body, status, list(kinds or []), int(position), texts
    row.save()
    return reply_object(row)


def delete_reply(reply_id: str) -> None:
    Reply.objects.filter(reply_id=reply_id).delete()


# ----- the products -----
def product_object(row: Product) -> dict:
    return {"id": row.product_id, "name": row.name, "kind": row.kind, "description": row.description, "icon": row.icon,
            "internal": row.internal, "retired": row.retired, "components": list(row.components or []), "assignee": row.assignee}


def products(*, everything: bool = False) -> list[dict]:
    """The picker's list: the apps then the libraries, each by name. The
    internal and the retired ones only for the team."""
    rows = [product_object(r) for r in Product.objects.all()]
    if not everything:
        rows = [r for r in rows if not r["internal"] and not r["retired"]]
    # The framework leads its group; the rest follow by name.
    rows.sort(key=lambda r: (PRODUCT_KINDS.index(r["kind"]) if r["kind"] in PRODUCT_KINDS else 9, r["id"] != "lib.ultracanvas", r["name"].lower()))
    return rows


def product(product_id: str) -> dict | None:
    row = Product.objects.filter(product_id=product_id).first() if product_id else None
    return product_object(row) if row else None


def owner_of(product_id: str) -> str:
    """Who new items about a product go to."""
    return Product.objects.filter(product_id=product_id).values_list("assignee", flat=True).first() or "" if product_id else ""


def put_product(product_id: str, *, name: str, kind: str, description: str = "", icon: str = "", internal: bool = False, retired: bool = False,
                components: list[str] | None = None, assignee: str = "") -> dict:
    row, _ = Product.objects.update_or_create(product_id=product_id, defaults={
        "name": name, "kind": kind, "description": description, "icon": icon, "internal": bool(internal), "retired": bool(retired),
        "components": list(components or []), "assignee": assignee})
    return product_object(row)


# ----- the items -----
def _marks(viewer, item_ids: list[int]) -> tuple[set[int], set[int]]:
    """Which of these items `viewer` voted for, and which they follow."""
    if viewer is None or not item_ids:
        return set(), set()
    return (set(Vote.objects.filter(user=viewer, item_id__in=item_ids).values_list("item_id", flat=True)),
            set(Follow.objects.filter(user=viewer, item_id__in=item_ids).values_list("item_id", flat=True)))


def item_object(row: Item, *, viewer=None, staff: bool = False, marks: tuple[set[int], set[int]] | None = None) -> dict:
    """An item as `viewer` may read it: the private fields only for the
    author and the team."""
    own = viewer is not None and row.author_id == viewer.pk
    fields = dict(row.fields or {})
    if not (own or staff):
        fields = {k: v for k, v in fields.items() if k not in PRIVATE_FIELDS}
    out = {"id": row.pk, "kind": row.kind, "product": row.product, "product_other": row.product_other, "component": row.component,
           "title": row.title, "body": row.body, "fields": fields, "private": row.private, "status": row.status,
           "release_target": row.release_target, "duplicate_of": row.duplicate_of_id or 0, "author_name": row.author_name, "own": own,
           "votes": row.votes, "comments": row.comments, "created_at": iso(row.created_at), "updated_at": iso(row.updated_at)}
    if staff:
        # The language the sender's app spoke: the one the team answers in.
        out.update({"priority": row.priority, "assignee": row.assignee, "author_id": str(row.author_id or ""), "language": row.language})
    if viewer is not None:
        voted, following = marks if marks is not None else _marks(viewer, [row.pk])
        out["voted"] = row.pk in voted
        out["following"] = row.pk in following
    return out


def readable(item_id: int, *, viewer=None, staff: bool = False) -> Item | None:
    """The item's row, or None when there is none or `viewer` may not read
    it: a private item of someone else's reads the same as none at all."""
    row = Item.objects.filter(pk=item_id).first()
    if row is None:
        return None
    if row.private and not staff and (viewer is None or row.author_id != viewer.pk):
        return None
    return row


def add_item(*, kind: str, product: str, product_other: str, component: str, title: str, body: str, fields: dict[str, str], private: bool,
             author, language: str = "") -> dict:
    now = timezone.now()
    row = Item.objects.create(kind=kind, product=product, product_other=product_other, component=component, title=title, body=body, fields=fields,
                              private=private, status="new", assignee=owner_of(product), author=author,
                              author_name=shown_name(author), votes=1, created_at=now, updated_at=now, language=language)
    # Whoever writes an item votes for it and follows it.
    Vote.objects.create(item=row, user=author)
    Follow.objects.create(item=row, user=author)
    mark_seen(row, author)
    return item_object(row, viewer=author)


def items_by(user, seconds: int) -> int:
    return Item.objects.filter(author=user, created_at__gte=timezone.now() - dt.timedelta(seconds=seconds)).count()


def comments_by(user, seconds: int) -> int:
    return Entry.objects.filter(author=user, kind=Entry.COMMENT, created_at__gte=timezone.now() - dt.timedelta(seconds=seconds)).count()


ORDERS = {"top": ("-votes", "-id"), "new": ("-id",), "active": ("-updated_at", "-id"), "old": ("id",)}


def list_items(*, viewer=None, staff: bool = False, mine: bool = False, kind: str = "", product: str = "", status: str = "",
               assignee: str | None = None, or_nobody: bool = False, query: str = "", sort: str = "top", offset: int = 0, limit: int = 50,
               help_too: bool = False, mailbox: str = "") -> tuple[list[dict], int]:
    """A page of items and how many there are in all. Without `staff` or
    `mine` only the public ones. The conversations of Help are in a list
    only when they are asked for (`help_too`, or as the kind): an
    application from before they were there knows nothing of them."""
    rows = Item.objects.all()
    if not help_too and kind != SUPPORT:
        rows = rows.exclude(kind=SUPPORT)
    if mine:
        rows = rows.filter(author=viewer)
    elif not staff:
        rows = rows.filter(private=False)
    if kind:
        rows = rows.filter(kind=kind)
    if product:
        rows = rows.filter(product=product)
    if mailbox:
        rows = rows.filter(help__mailbox=mailbox)
    if status == "open":
        rows = rows.exclude(status__in=CLOSED_STATUSES)
    elif status:
        rows = rows.filter(status=status)
    if assignee is not None:
        rows = rows.filter(assignee__in=[assignee, ""] if or_nobody else [assignee])
    # Nothing but short words ("VM", a word of two Chinese characters): they are looked for as they were typed.
    for word in words_of(query) or ([query.strip()] if query.strip() else []):
        said = Q(title__icontains=word) | Q(body__icontains=word)
        if staff:   # the thread as well, with the notes: nobody else searches those
            said |= Q(pk__in=Entry.objects.filter(body__icontains=word).exclude(kind=Entry.STATUS).values("item"))
        rows = rows.filter(said)
    total = rows.count()
    page = list(rows.order_by(*ORDERS.get(sort, ORDERS["top"]))[offset:offset + limit])
    marks = _marks(viewer, [r.pk for r in page])
    return [item_object(r, viewer=viewer, staff=staff, marks=marks) for r in page], total


def similar(title: str, *, kind: str = "", limit: int = 5) -> list[dict]:
    """The public items whose titles share the most words with this one:
    what a person is shown before they write the same thing again."""
    words = words_of(title)
    if not words:
        return []
    score = Value(0, output_field=IntegerField())
    for word in words:
        score = score + Case(When(title__icontains=word, then=Value(1)), default=Value(0), output_field=IntegerField())
    rows = Item.objects.filter(private=False).exclude(status="duplicate")
    if kind:
        rows = rows.filter(kind=kind)
    # One shared word is a match only for a one-word title.
    need = 1 if len(words) == 1 else 2
    rows = rows.annotate(score=score).filter(score__gte=need).order_by("-score", "-votes", "-id")[:limit]
    return [item_object(r) for r in rows]


def update_item(row: Item, **changes: Any) -> None:
    if not changes:
        return
    for name, value in changes.items():
        setattr(row, name, value)
    row.updated_at = timezone.now()
    row.save(update_fields=[*changes, "updated_at"])


# ----- the thread -----
def add_entry(row: Item, *, kind: str, author=None, author_name: str, staff: bool, body: str, operator: str = "") -> dict:
    now = timezone.now()
    entry = Entry.objects.create(item=row, kind=kind, author=author, author_name=author_name, staff=staff, operator=operator, body=body,
                                 created_at=now)
    # A note for the team is nobody else's news: it leaves the item as it was.
    changes: dict[str, Any] = {}
    if kind == Entry.COMMENT:
        changes["comments"] = F("comments") + 1
    if staff and kind != Entry.NOTE:
        changes["team_activity_at"] = now
    if changes:
        Item.objects.filter(pk=row.pk).update(updated_at=now, **changes)
        row.refresh_from_db()
    return {"id": entry.pk, "item_id": row.pk, "kind": kind, "author_name": author_name, "staff": staff, "body": body, "created_at": iso(now)}


# "That was not me" (accounts/factor_removal.py): who presses it is taken for the person.
THEIR_LINK = re.compile(r"https?://\S+/factor-removal/\S+")


def entries(row: Item, *, viewer=None, staff: bool = False) -> list[dict]:
    rows = row.entries.all() if staff else row.entries.exclude(kind=Entry.NOTE)
    return [{"id": e.pk, "kind": e.kind, "author_name": e.author_name, "staff": e.staff, "body": THEIR_LINK.sub("(a link only they get)", e.body) if staff else e.body,
             "own": viewer is not None and e.author_id == viewer.pk, "created_at": iso(e.created_at)} for e in rows]


def set_status(row: Item, who: dict, status: str) -> None:
    """The team's new status, and the change as an entry of the thread."""
    change_status(row, status, author_name=who["name"], staff=True, operator=who["id"])


def change_status(row: Item, status: str, *, author_name: str, staff: bool = False, operator: str = "") -> None:
    from . import conversations

    update_item(row, status=status)
    add_entry(row, kind=Entry.STATUS, author_name=author_name, staff=staff, body=status, operator=operator)
    if row.kind == SUPPORT:
        conversations.status_changed(row, status)


# ----- votes, follows, what was read -----
def _count_votes(row: Item) -> int:
    votes = Vote.objects.filter(item=row).count()
    Item.objects.filter(pk=row.pk).update(votes=votes)
    row.votes = votes
    return votes


def set_vote(row: Item, user, on: bool) -> int:
    if on:
        Vote.objects.get_or_create(item=row, user=user)
    else:
        Vote.objects.filter(item=row, user=user).delete()
    return _count_votes(row)


def set_follow(row: Item, user, on: bool) -> None:
    if on:
        Follow.objects.get_or_create(item=row, user=user)
    else:
        Follow.objects.filter(item=row, user=user).delete()


def merge(duplicate: Item, into: Item) -> None:
    """The duplicate's votes and followers counted on the item it repeats,
    each person once."""
    for model in (Vote, Follow):
        have = set(model.objects.filter(item=into).values_list("user_id", flat=True))
        model.objects.bulk_create([model(item=into, user_id=user_id)
                                   for user_id in model.objects.filter(item=duplicate).values_list("user_id", flat=True) if user_id not in have])
    _count_votes(into)


def mark_seen(row: Item, user) -> None:
    """Everything on the item so far is read."""
    last = row.entries.aggregate(last=Max("id"))["last"] or 0
    Seen.objects.update_or_create(item=row, user=user, defaults={"entry_id": last})


def unread(row: Item, user) -> int:
    """How many entries others wrote on the item since this person last
    read it (the team's notes never count)."""
    return unread_of([row.pk], user).get(row.pk, 0)


def unread_of(item_ids: list[int], user) -> dict[int, int]:
    """The same for a list's items at once."""
    if not item_ids:
        return {}
    seen = dict(Seen.objects.filter(user=user, item_id__in=item_ids).values_list("item_id", "entry_id"))
    counts: dict[int, int] = {}
    rows = Entry.objects.filter(item_id__in=item_ids).exclude(kind=Entry.NOTE).exclude(author=user).values_list("item_id", "id")
    for item_id, entry_id in rows:
        if entry_id > seen.get(item_id, 0):
            counts[item_id] = counts.get(item_id, 0) + 1
    return counts


def followed(user, limit: int = 200) -> list[Item]:
    """The items a person follows that are someone else's and that they
    may read, the latest first."""
    rows = Item.objects.filter(follow_rows__user=user).exclude(author=user).filter(private=False).order_by("-id")
    return list(rows[:limit])


# ----- attachments -----
def attachment_path(sha256: str) -> Path:
    return Path(settings.FEEDBACK_DIR) / sha256[:2] / sha256


def file_name(name: str) -> str:
    """The name is shown, never opened: its last part, without what a path
    or a header could be made of."""
    return re.sub(r"[\x00-\x1f\x7f\"<>|:*?\\/\u202a-\u202e\u2066-\u2069]", "_", name.replace("\\", "/").rsplit("/", 1)[-1]).strip(" .")[:120]


def keep_file(data: bytes) -> str:
    """The bytes under their hash; the hash."""
    sha256 = hashlib.sha256(data).hexdigest()
    path = attachment_path(sha256)
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        partial = path.with_suffix(".part")
        partial.write_bytes(data)
        partial.replace(path)
    return sha256


def attachment_object(row: Attachment) -> dict:
    return {"id": row.pk, "item_id": row.item_id, "name": row.name, "media_type": row.media_type, "size": row.size, "sha256": row.sha256,
            "created_at": iso(row.created_at)}


def add_attachment(row: Item, *, name: str, media_type: str, data: bytes, author) -> dict:
    return attachment_object(Attachment.objects.create(item=row, name=name, media_type=media_type, size=len(data), sha256=keep_file(data),
                                                       author=author))


def attachments(row: Item, *, readable_by_asker: bool) -> list[dict]:
    """Their names are part of the report; their bytes are for the author
    and the team."""
    return [{"id": a.pk, "name": a.name, "size": a.size, "media_type": a.media_type, "readable": readable_by_asker} for a in row.attachments.all()]


# ----- the numbers -----
def counts(*, help_too: bool = False) -> dict[str, Any]:
    """What the team's dashboard shows: how many items there are by kind
    and by status, how many are open, how many of those nobody has taken,
    how many came in the last seven days, and the products with the most
    open items."""
    def by(rows, name: str) -> dict[str, int]:
        return {r[name]: r["n"] for r in rows.values(name).annotate(n=Count("id")).order_by()}

    everything = Item.objects.all() if help_too else Item.objects.exclude(kind=SUPPORT)
    still_open = everything.exclude(status__in=CLOSED_STATUSES)
    by_kind, open_by_kind = by(everything, "kind"), by(still_open, "kind")
    by_product = [{"product": product_id, "open": n} for product_id, n in by(still_open, "product").items()]
    by_product.sort(key=lambda r: (-r["open"], r["product"]))
    return {"items": sum(by_kind.values()), "by_kind": by_kind, "by_status": by(everything, "status"),
            "open": sum(open_by_kind.values()), "open_by_kind": open_by_kind,
            "unassigned": still_open.filter(assignee="").count(),
            "new_week": everything.filter(created_at__gte=timezone.now() - dt.timedelta(days=7)).count(),
            "by_product": by_product[:12]}
