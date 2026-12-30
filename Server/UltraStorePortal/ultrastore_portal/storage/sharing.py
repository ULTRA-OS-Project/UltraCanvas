"""A stored file that somebody without an account may fetch: ChatCube's way
of sending a large file (Docs/Modules/UltraIM/README.md, "Large files").

The account's application asks for the file's **word** (`share`), 32 random
bytes as text, and gives it to whoever is to have the file; whoever says it
gets a link to the storage (`fetch`), without an account.

- **It is no web address.** The word goes into a request of an application,
  not into a browser: nothing here can be sent around as a page, a picture
  or a download, and the portal is nobody's free web space.
- **What it opens is what was stored.** ChatCube encrypts a file before it
  stores it, and the key is in the message, end to end encrypted, and never
  here: the portal and the storage hold bytes nobody but the receivers can
  read, under a name that is chance.
- **How large** such a file may be is the operator's to say, for the
  accounts that pay for storage and for those that do not
  (`services.chat_file_bytes`).
- **It ends with the file**: deleted, unshared, or its account erased, the
  word opens nothing. An account that is closed or suspended shares nothing
  meanwhile.
- **It can be stopped** by the operator's staff, by the word a report names
  (`stop`): nobody fetches the file any more, and its account cannot share
  it again.

What the portal knows of it: how large, when it was stored, how often it was
fetched. Not what it is, nor for whom.

Version: 0.2.0 - a link to fetch a file is counted, for what the hoster charges (hosters.py)
Version: 0.1.0
"""

from __future__ import annotations

from django.db import transaction
from django.db.models import F
from django.utils import timezone

from ..store.services import audit
from . import files, hosters, objects, services
from .files import Refused
from .models import SharedFile

LINK_SECONDS = 15 * 60   # to begin with it; a transfer that runs is not cut off


def most_bytes(file_bytes: int) -> int:
    """How large what is stored may be for a file of this size: encrypting
    it adds a little (ChatCube: 16 bytes to every 64 KiB)."""
    return file_bytes + file_bytes // 1000 + 64 * 1024 if file_bytes else 0


@transaction.atomic
def share(user, path) -> SharedFile:
    """The word for a stored file; asked again, the same."""
    user = files._lock(user)
    item = files._find(user, files.names_of(path))
    if item is None or item.is_folder:
        raise Refused(409, "is_a_folder", "A folder cannot be shared")
    there = SharedFile.objects.filter(item=item).first()
    if there is not None:
        if there.stopped is not None:
            raise Refused(403, "stopped", "This file was stopped and cannot be shared")
        return there
    allowed = services.chat_file_bytes(services.purchases(user))
    if not allowed:
        raise Refused(403, "not_in_plan", "Sending files through the cloud comes with paid storage")
    if item.content.size > most_bytes(allowed):
        raise Refused(413, "too_large", "This file is larger than this account may send", most_bytes=allowed)
    return SharedFile.objects.create(item=item)


@transaction.atomic
def unshare(user, path) -> bool:
    """The word opens nothing any more; the file stays. Whether there was one."""
    user = files._lock(user)
    item = files._find(user, files.names_of(path))
    # A stopped one stays, or taking it back would be the way around the stop.
    return bool(SharedFile.objects.filter(item=item, stopped=None).delete()[0]) if item else False


def fetch(word) -> tuple[SharedFile, objects.Link]:
    """The link to the file this word stands for."""
    bucket = files._bucket()
    there = SharedFile.objects.select_related("item__content", "item__user").filter(word=word).first() if isinstance(word, str) and word else None
    if there is None:
        raise Refused(404, "not_found", "This file is not there any more")
    if there.stopped is not None:
        raise Refused(410, "stopped", "This file was stopped and cannot be fetched")
    if not there.item.user.is_active:
        raise Refused(410, "account_closed", "The account that keeps this file is closed")
    SharedFile.objects.filter(pk=there.pk).update(fetched=F("fetched") + 1, last_fetched=timezone.now())
    hosters.count(reads=1, bytes_out=there.item.content.size)
    # Under a name of its own: the file's is its owner's.
    return there, bucket.get_link(there.item.content.object_key, LINK_SECONDS, "file")


def stop(word: str, because: str, actor) -> SharedFile:
    """The operator's staff: nobody fetches this file any more."""
    there = SharedFile.objects.filter(word=word.strip()).first()
    if there is None:
        raise services.Refused("There is no shared file with this word: it was deleted, or the word is not whole.")
    if not because.strip():
        raise services.Refused("Say why it is stopped: the audit log keeps it.")
    if there.stopped is None:
        there.stopped, there.because = timezone.now(), because.strip()[:200]
        there.save(update_fields=["stopped", "because"])
        audit(actor, "storage.stop", "shared_file", str(there.pk), because=there.because, account=there.item.user_id)
    return there


def allow(word: str, actor) -> SharedFile:
    """A stop taken back."""
    there = SharedFile.objects.filter(word=word.strip()).first()
    if there is None:
        raise services.Refused("There is no shared file with this word: it was deleted, or the word is not whole.")
    if there.stopped is not None:
        there.stopped, there.because = None, ""
        there.save(update_fields=["stopped", "because"])
        audit(actor, "storage.allow", "shared_file", str(there.pk), account=there.item.user_id)
    return there
