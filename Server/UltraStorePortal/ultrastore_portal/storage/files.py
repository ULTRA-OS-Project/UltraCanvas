"""What an account keeps: its folders and files, and the way of a file's
bytes to the storage and back.

The portal holds the tree - names, sizes, dates - and the limit; the bytes
are objects in a bucket (objects.py) that an application stores and fetches
itself with a link for one of them. A file is stored in two steps:

    begin_upload   the size is held against the limit and counts from here
                   on; a link for one object of exactly this size, good for
                   LINK_SECONDS and once
    finish_upload  the storage is asked whether the object is there and how
                   large it is; only then the file is in the tree, in the
                   place of one that had the name before

- **The limit is binding here.** Nobody gets a link for more than fits, and
  what is stored without being finished is no file and is deleted.
- **A limit that shrank deletes nothing**: what is there can be fetched,
  moved and deleted; new files are refused until there is room. So it is
  with an account the operator stopped (accounts.py).
- **Two applications at once** are held apart by a lock on the account's
  row; a second upload to the same place ends the first.
- **A deleted file is deleted**: its object goes right after the change is
  committed, and what the storage did not answer to then goes with
  `maintain` (a daily timer: `ultrastore-portal storage maintain`).
- **The files are not encrypted end to end by this.** The storage encrypts
  what it keeps with keys of its own, and whoever runs the portal could
  read it. An application that promises more encrypts a file before it
  stores it; the portal never looks into one.
- **Names** are the person's: they stand in the database and in no log, no
  address and no page of the staff.

Version: 0.3.0 - what is kept is written down once a day, and the requests are counted (hosters.py)
Version: 0.2.0 - an account the operator stopped stores nothing new
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import logging
import unicodedata
from dataclasses import dataclass

from django.db import transaction
from django.db.models import Count, Q, Sum
from django.utils import timezone

from ..accounts.models import User
from . import hosters, objects, services
from .models import AccountStorage, StoredContent, StoredItem

log = logging.getLogger(__name__)

LINK_SECONDS = 15 * 60                  # to begin with it; a transfer that runs is not cut off
UPLOAD_TIME = dt.timedelta(hours=24)    # an upload that is not finished by then never will be
MAX_ITEMS = 200_000                     # folders and files of one account
MAX_DEPTH = 64
PAGE = 1000                             # of a listing
ORPHAN_AGE = dt.timedelta(days=2)


class Refused(Exception):
    """A request that cannot be done: the status, the code an application
    acts on, and the sentence for the person."""

    def __init__(self, status: int, code: str, description: str, **detail) -> None:
        super().__init__(description)
        self.status, self.code, self.description, self.detail = status, code, description, detail


# ------------------------------------------------------------------- the tree

def names_of(path) -> list[str]:
    """The names a path goes through: "/Photos/a.jpg" -> ["Photos", "a.jpg"], "/" -> []."""
    if not isinstance(path, str) or not path.startswith("/"):
        raise Refused(400, "bad_path", "A path begins with /")
    names = [unicodedata.normalize("NFC", name) for name in path.split("/") if name]
    if len(names) > MAX_DEPTH:
        raise Refused(400, "bad_path", f"A path has at most {MAX_DEPTH} folders")
    for name in names:
        # No name may lead anywhere else on the machine that fetches the file.
        if name in (".", "..") or "\\" in name or any(unicodedata.category(letter) in ("Cc", "Cs") for letter in name):
            raise Refused(400, "bad_name", "This name cannot be used")
        if len(name) > 255 or len(name.encode()) > 1020:
            raise Refused(400, "bad_name", "This name is too long")
    return names


def _find(user, names: list[str]) -> StoredItem | None:
    """The item at the end of these names, None for the top; Refused when there is none."""
    item = None
    for name in names:
        item = StoredItem.objects.select_related("content").filter(slot=StoredItem.slot_of(user.pk, item and item.pk, name)).first()
        if item is None:
            raise Refused(404, "not_found", "There is no such file or folder")
    return item


def _folder(user, names: list[str]) -> StoredItem | None:
    item = _find(user, names)
    if item is not None and not item.is_folder:
        raise Refused(409, "not_a_folder", "This is a file, not a folder")
    return item


def _place(user, path) -> tuple[StoredItem | None, str, str, StoredItem | None]:
    """Where something new is to go: the folder, the name, the slot, and what has the name now."""
    names = names_of(path)
    if not names:
        raise Refused(400, "bad_path", "The top folder is always there")
    folder = _folder(user, names[:-1])
    slot = StoredItem.slot_of(user.pk, folder and folder.pk, names[-1])
    return folder, names[-1], slot, StoredItem.objects.select_related("content").filter(slot=slot).first()


def _lock(user):
    """One change of an account's tree at a time."""
    return User.objects.select_for_update().get(pk=user.pk)


def _room_for_an_item(user) -> None:
    if StoredItem.objects.filter(user=user).count() >= MAX_ITEMS:
        raise Refused(507, "too_many_files", f"An account keeps at most {MAX_ITEMS} files and folders")


@dataclass(frozen=True)
class Page:
    of_folder: bool           # False: the path is a file's, and it is the one item
    items: list[StoredItem]
    next: int | None = None   # where the next page goes on; None at the end


def listing(user, path, after=None) -> Page:
    """What is in a folder, PAGE at a time. Of a file: the file."""
    if after is not None and (not isinstance(after, int) or isinstance(after, bool) or not 0 <= after < 2 ** 63):
        raise Refused(400, "bad_request", "`after` is the `next` of the page before")
    names = names_of(path)
    item = _find(user, names)
    if item is not None and not item.is_folder:
        return Page(False, [item])
    rows = list(StoredItem.objects.select_related("content").filter(user=user, folder=item, pk__gt=after or 0).order_by("pk")[:PAGE + 1])
    return Page(True, rows[:PAGE], rows[PAGE - 1].pk if len(rows) > PAGE else None)


@transaction.atomic
def make_folder(user, path) -> tuple[StoredItem, bool]:
    """The folder, and whether it is new."""
    user = _lock(user)
    folder, name, slot, there = _place(user, path)
    if there is not None:
        if there.is_folder:
            return there, False
        raise Refused(409, "exists", "A file has this name already")
    _room_for_an_item(user)
    return StoredItem.objects.create(user=user, folder=folder, name=name, slot=slot, is_folder=True), True


@transaction.atomic
def move(user, source, target) -> StoredItem:
    """Another name, another folder, or both."""
    user = _lock(user)
    item = _find(user, names_of(source))
    if item is None:
        raise Refused(400, "bad_path", "The top folder stays where it is")
    folder, name, slot, there = _place(user, target)
    if there is not None and there.pk != item.pk:
        raise Refused(409, "exists", "This name is taken")
    above = folder
    while above is not None:
        if above.pk == item.pk:
            raise Refused(409, "into_itself", "A folder cannot be moved into itself")
        above = above.folder
    item.folder, item.name, item.slot = folder, name, slot
    item.save(update_fields=["folder", "name", "slot"])
    return item


@transaction.atomic
def delete(user, path) -> int:
    """A file, or a folder with everything in it. How many files and folders went."""
    user = _lock(user)
    item = _find(user, names_of(path))
    if item is None:
        raise Refused(400, "bad_path", "The top folder stays: delete what is in it")
    found, level = [item.pk], [item.pk]
    while level:
        level = [pk for chunk in _chunks(level) for pk in StoredItem.objects.filter(folder__in=chunk).values_list("pk", flat=True)]
        found += level
    keys = [key for chunk in _chunks(found) for key in StoredContent.objects.filter(item__in=chunk).values_list("key", flat=True)]
    for chunk in _chunks(found[::-1]):   # the deepest first
        StoredItem.objects.filter(pk__in=chunk).delete()
    _drop(keys)
    return len(found)


def _chunks(values: list, size: int = 500):
    return (values[start:start + size] for start in range(0, len(values), size))


# ----------------------------------------------------------- the files' bytes

@dataclass(frozen=True)
class Usage:
    used: int    # what is kept, and what is on its way
    limit: int

    @property
    def free(self) -> int:
        return max(0, self.limit - self.used)


def usage(user) -> Usage:
    used = StoredContent.objects.filter(user=user, state__in=StoredContent.COUNTED).aggregate(all=Sum("size"))["all"] or 0
    return Usage(int(used), services.to_bytes(services.limit_gigabytes(user, services.purchases(user))))


def _bucket() -> objects.Bucket:
    if not objects.connected():
        raise Refused(503, "not_connected", "There is no cloud storage here yet")
    return objects.bucket()


def _date(text) -> dt.datetime | None:
    """A file's own date as an application says it; one before 1970 or in
    the future is a clock's mistake and is left out."""
    if text is None:
        return None
    try:
        when = dt.datetime.fromisoformat(text)
    except (TypeError, ValueError):
        when = None
    if when is None or when.tzinfo is None:
        raise Refused(400, "bad_date", "`modified` is a date and time with its zone: 2026-12-23T10:00:00Z")
    try:
        when = when.astimezone(dt.timezone.utc)
    except OverflowError:
        return None
    return when if dt.datetime(1970, 1, 1, tzinfo=dt.timezone.utc) <= when <= timezone.now() + dt.timedelta(days=1) else None


def begin_upload(user, path, size, modified=None) -> tuple[StoredContent, objects.Link]:
    """Room for a file of this size, and the link to store it."""
    bucket, modified = _bucket(), _date(modified)
    if not isinstance(size, int) or isinstance(size, bool) or size < 0:
        raise Refused(400, "bad_size", "`size` is the file's size in bytes")
    if size > objects.MAX_OBJECT:
        raise Refused(413, "too_large", "This file is too large: one file has less than 5 GB", most_bytes=objects.MAX_OBJECT)
    if not user.email_verified:
        raise Refused(403, "unverified", "Confirm the account's email address first")
    with transaction.atomic():
        user = _lock(user)
        if why := services.stopped(user):
            raise Refused(423, "stopped", f"This account stores nothing new at the moment: {why}")
        folder, name, slot, there = _place(user, path)
        if there is None:
            _room_for_an_item(user)
        elif there.is_folder:
            raise Refused(409, "is_a_folder", "A folder has this name already")
        _drop(list(StoredContent.objects.filter(user=user, slot=slot, state=StoredContent.UPLOADING).values_list("key", flat=True)))
        now = usage(user)
        # The file it takes the place of goes once the new one is there; a
        # smaller one in its place is room made, also over the limit.
        more = size - (there.content.size if there else 0)
        if more > 0 and now.used + more > now.limit:
            raise Refused(507, "storage_full", "The cloud storage is full: delete files, or get more storage",
                          used_bytes=now.used, limit_bytes=now.limit, needed_bytes=size)
        content = StoredContent.objects.create(user=user, size=size, folder=folder, name=name, slot=slot, modified=modified,
                                               link_until=timezone.now() + dt.timedelta(seconds=LINK_SECONDS))
    return content, bucket.put_link(content.object_key, size, LINK_SECONDS)


def _upload(user, key) -> StoredContent:
    content = StoredContent.objects.filter(user=user, key=key).first() if isinstance(key, str) else None
    if content is None:
        raise Refused(404, "no_such_upload", "There is no such upload")
    return content


def finish_upload(user, key) -> StoredItem:
    """The stored object, as a file in the tree. Asked again - the answer
    was lost on its way - it answers the same."""
    bucket, content = _bucket(), _upload(user, key)
    if content.state == StoredContent.UPLOADING:
        try:
            size = bucket.size_of(content.object_key)
        except objects.ObjectsError as failed:
            log.warning("Cloud storage: %s", failed)
            raise Refused(502, "storage_unreachable", "The storage does not answer. Try again in a moment") from failed
        if size is None:
            raise Refused(409, "not_uploaded", "The file has not arrived at the storage")
        if size != content.size:   # the storage holds a link to its size; this is for one that does not
            _drop([content.key])
            raise Refused(409, "wrong_size", "The file that arrived is not as large as it was said to be")
        hosters.count(writes=1, reads=1)   # it was stored, and looked at above
    with transaction.atomic():
        user = _lock(user)
        content.refresh_from_db()
        if content.state == StoredContent.KEPT:
            return content.item
        if content.state == StoredContent.GONE:
            raise Refused(409, "upload_ended", "This upload was ended: another one took its place, it took too long, or the account stores nothing new")
        if content.slot != StoredItem.slot_of(user.pk, content.folder_id, content.name):   # the folder it was for was deleted
            _drop([content.key])
            result = None
        else:
            result = _put_in_place(user, content)
    if result is None:   # raised after the commit, so that the upload stays ended
        raise Refused(409, "folder_gone", "The place this file was for is not there any more")
    return result


def _put_in_place(user, content: StoredContent) -> StoredItem | None:
    there = StoredItem.objects.select_related("content").filter(slot=content.slot).first()
    if there is not None and there.is_folder:   # made meanwhile
        _drop([content.key])
        return None
    content.state = StoredContent.KEPT
    content.save(update_fields=["state"])
    modified = content.modified or timezone.now()
    if there is None:
        return StoredItem.objects.create(user=user, folder=content.folder, name=content.name, slot=content.slot, content=content, modified=modified)
    before, there.content, there.modified = there.content, content, modified
    there.save(update_fields=["content", "modified"])
    _drop([before.key])
    return there


def end_uploads(user) -> None:
    """What is on its way does not become a file any more."""
    _drop(list(StoredContent.objects.filter(user=user, state=StoredContent.UPLOADING).values_list("key", flat=True)))


def cancel_upload(user, key) -> None:
    content = _upload(user, key)
    if content.state == StoredContent.KEPT:
        raise Refused(409, "finished", "This upload is finished: delete the file")
    _drop([content.key])


def download(user, path) -> tuple[StoredItem, objects.Link]:
    bucket, item = _bucket(), _find(user, names_of(path))
    if item is None or item.is_folder:
        raise Refused(409, "is_a_folder", "A folder is fetched file by file")
    hosters.count(reads=1, bytes_out=item.content.size)
    return item, bucket.get_link(item.content.object_key, LINK_SECONDS, item.name)


# ------------------------------------------------------- what is nobody's now

def _drop(keys: list[str]) -> None:
    """These contents are nobody's any more. Their objects are deleted once
    the change is committed; a storage that does not answer then is asked
    again by `maintain`."""
    if not keys:
        return
    for chunk in _chunks(keys):
        StoredContent.objects.filter(key__in=chunk).update(state=StoredContent.GONE)
    transaction.on_commit(lambda: _sweep_quietly(keys))


def _sweep_quietly(keys: list[str]) -> None:
    try:
        sweep(StoredContent.objects.filter(key__in=keys[:500]))   # a large folder's rest waits for the timer, and nobody for it
    except objects.ObjectsError as failed:
        log.warning("Cloud storage: %d deleted file(s) wait for the next maintain: %s", len(keys), failed)


def sweep(among=None) -> int:
    """The objects of contents that are nobody's, deleted at the storage.
    How many rows went: one stays while the link that could store its object
    again is still good."""
    if not objects.connected():
        return 0
    rows, bucket, gone = (StoredContent.objects.all() if among is None else among), objects.bucket(), 0
    rows = rows.filter(Q(state=StoredContent.GONE) | Q(user=None)).filter(item=None)
    last = 0
    while batch := list(rows.filter(pk__gt=last).order_by("pk")[:500]):
        last = batch[-1].pk
        kept = bucket.delete([content.object_key for content in batch])
        over = [content.pk for content in batch if content.link_until < timezone.now() and content.object_key not in kept]
        gone += StoredContent.objects.filter(pk__in=over).delete()[0]
        if kept:
            log.warning("Cloud storage: %d object(s) could not be deleted", len(kept))
    return gone


def erase(user) -> None:
    """The account is erased (accounts/closure.py): nothing it kept stays."""
    keys = list(StoredContent.objects.filter(user=user).values_list("key", flat=True))
    StoredItem.objects.filter(user=user).delete()
    _drop(keys)
    StoredContent.objects.filter(user=user).update(user=None, name="", slot="")
    AccountStorage.objects.filter(user=user).delete()


def maintain() -> dict:
    """The daily timer: uploads nobody finished ended, every object that is
    nobody's deleted, and what is kept today written down (hosters.py)."""
    hosters.record(totals())   # first: a storage that does not answer takes nothing from the day
    late = list(StoredContent.objects.filter(state=StoredContent.UPLOADING, created__lt=timezone.now() - UPLOAD_TIME).values_list("key", flat=True))
    for chunk in _chunks(late):
        StoredContent.objects.filter(key__in=chunk).update(state=StoredContent.GONE)
    deleted = sweep()
    return {"ended": len(late), "deleted": deleted, "waiting": StoredContent.objects.filter(state=StoredContent.GONE).count()}


@dataclass
class Comparison:
    objects: int = 0
    bytes: int = 0
    unknown: int = 0          # objects the portal knows nothing of, older than ORPHAN_AGE
    unknown_bytes: int = 0
    deleted: int = 0
    missing: int = 0          # files whose object is not there


def compare(delete_unknown: bool = False) -> Comparison:
    """The bucket beside the portal's own books. It says what does not fit;
    it deletes only when told to - a portal set up on another one's bucket
    knows none of the files in it."""
    bucket, result, begun, seen = objects.bucket(), Comparison(), timezone.now(), 0

    def look(batch: list[objects.Stored]) -> None:
        nonlocal seen
        rows = dict(StoredContent.objects.filter(key__in=[row.key[len(objects.PREFIX):] for row in batch]).values_list("key", "state"))
        seen += sum(state == StoredContent.KEPT for state in rows.values())
        unknown = [row for row in batch if row.key[len(objects.PREFIX):] not in rows and row.modified < begun - ORPHAN_AGE]
        result.unknown += len(unknown)
        result.unknown_bytes += sum(row.size for row in unknown)
        if delete_unknown and unknown:
            result.deleted += len(unknown) - len(bucket.delete([row.key for row in unknown]))

    kept, batch = StoredContent.objects.filter(state=StoredContent.KEPT, created__lt=begun).count(), []
    for row in bucket.objects():
        result.objects, result.bytes = result.objects + 1, result.bytes + row.size
        batch.append(row)
        if len(batch) == 500:
            look(batch)
            batch = []
    if batch:
        look(batch)
    result.missing = max(0, kept - seen)
    return result


def totals() -> dict:
    """For the operator: how much is kept, for how many accounts. No names."""
    row = StoredContent.objects.filter(state=StoredContent.KEPT).aggregate(bytes=Sum("size"), files=Count("pk"), accounts=Count("user", distinct=True))
    return {"bytes": int(row["bytes"] or 0), "files": row["files"], "accounts": row["accounts"]}
