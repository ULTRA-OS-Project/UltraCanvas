"""A paper: an authority on the organisation's letterhead, a trade licence.
It decides nothing by itself - an operator looks at it, writes down what it
says, and it is gone.

The file is encrypted with a key made for it alone, and lies outside every
folder that is served; its key is sealed (seal.py) in its row. Deleting the
row is enough to make the file unreadable, in every backup of the disk as
well. On its way there it is in memory only (`InMemory`): Django would write a
large upload to /tmp first, as it came. It goes with the decision, and after EVIDENCE_DAYS (14) whether one was
made or not.

Version: 0.1.0
"""

from __future__ import annotations

import io
import secrets
import time
from functools import partial

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from django.conf import settings
from django.core.files.uploadedfile import InMemoryUploadedFile
from django.core.files.uploadhandler import FileUploadHandler
from django.db import transaction

from .. import constants, seal
from ..db import alias
from ..models import Evidence
from .base import Answer, Method


class InMemory(FileUploadHandler):
    """An upload that touches no disk before it is encrypted. What is over the
    size a paper may have is counted and not kept: it is refused by its size."""

    def new_file(self, *args, **kwargs) -> None:
        super().new_file(*args, **kwargs)
        self.kept = io.BytesIO()

    def receive_data_chunk(self, raw_data, start):
        if start <= constants.EVIDENCE_MB * 1024 * 1024:
            self.kept.write(raw_data)

    def file_complete(self, file_size):
        self.kept.seek(0)
        return InMemoryUploadedFile(self.kept, self.field_name, self.file_name, self.content_type, file_size, self.charset, self.content_type_extra)


def _path(file_id: str):
    return settings.VERIFY_DIR / file_id


def media_type(start: bytes) -> str:
    return next((name for magic, name in constants.EVIDENCE_TYPES.items() if start.startswith(magic)), "")


def keep(case, data: bytes, kind: str) -> Evidence:
    row = Evidence(case=case, media_type=kind, size=len(data))
    key, nonce = secrets.token_bytes(32), secrets.token_bytes(12)
    row.sealed_key = seal.seal("paper " + row.file_id, key)
    settings.VERIFY_DIR.mkdir(parents=True, exist_ok=True, mode=0o700)
    _path(row.file_id).write_bytes(nonce + AESGCM(key).encrypt(nonce, data, row.file_id.encode()))
    row.save()
    return row


def look(row: Evidence) -> bytes | None:
    """The paper; None when it does not open with the key there is, or its file is gone."""
    key = seal.unseal("paper " + row.file_id, row.sealed_key)
    if key is None:
        return None
    try:
        kept = _path(row.file_id).read_bytes()
        return AESGCM(key).decrypt(kept[:12], kept[12:], row.file_id.encode())
    except (OSError, InvalidTag, ValueError):
        return None


def remove(rows) -> int:
    """The papers: their keys now, their files once that is committed."""
    gone = 0
    for row in list(rows):
        path = _path(row.file_id)
        row.delete()
        transaction.on_commit(partial(path.unlink, missing_ok=True), using=alias())
        gone += 1
    return gone


def strays() -> int:
    """Files no row names, a day old: one was written and its transaction undone."""
    if not settings.VERIFY_DIR.is_dir():
        return 0
    known, gone, before = set(Evidence.objects.values_list("file_id", flat=True)), 0, time.time() - 86400
    for path in settings.VERIFY_DIR.iterdir():
        if path.name not in known and path.stat().st_mtime < before:
            path.unlink(missing_ok=True)
            gone += 1
    return gone


class DocumentMethod(Method):
    key, name, gives = "document", "A paper an operator looks at", ""

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        upload = given["file"]
        if upload.size > constants.EVIDENCE_MB * 1024 * 1024:
            return Answer(False, f"A paper is at most {constants.EVIDENCE_MB} MB.")
        if case.evidence.count() >= constants.EVIDENCE_PER_CASE:
            return Answer(False, f"At most {constants.EVIDENCE_PER_CASE} papers: remove one first.")
        data = upload.read()
        kind = media_type(data)
        if not kind:
            return Answer(False, "A paper is a PDF, a PNG or a JPEG file.")
        row = keep(case, data, kind)
        return Answer(None, "The paper is here. It is deleted once it is decided on.", {"paper": row.pk})
