"""A picture of an identity document, for an operator to look at. That is
*seen*, and no more: whoever has somebody's document can photograph it.

The person's own device prepares it before anything is sent - *Copy for
UltraVerify* and the date across it, the document's number covered
(static/portal/picture.js, Apps/UltraVerify/core/DocumentPicture.cpp). What arrives
is opened in memory and written anew before it is encrypted:

- what a camera writes beside a picture - the place, the device, the time -
  is not copied;
- a line under it says that it is a copy and for whom, whatever sent it;
- it is no larger than it takes to read it.

Then it is a paper like any other (document.py): encrypted with a key of its
own, gone with the decision, after 14 days at the latest.

Version: 0.2.0
"""

from __future__ import annotations

import io

from django.utils import timezone
from PIL import Image, ImageDraw, ImageFont, ImageOps

from .. import constants
from ..models import Proof
from . import document, person
from .base import Answer, Method

SENT = ("JPEG", "PNG")
MOST_PIXELS = 50_000_000        # what a telephone makes; a small file can claim to be far more


class NoPicture(Exception):
    """Its words are for the person."""


def clean(data: bytes, today) -> bytes:
    """The picture written anew, as a JPEG, with the line under it."""
    try:
        with Image.open(io.BytesIO(data), formats=SENT) as sent:
            if sent.width * sent.height > MOST_PIXELS:
                raise NoPicture("The picture is too large: take it with fewer pixels.")
            if min(sent.size) < constants.PICTURE_LEAST:
                raise NoPicture("The picture is too small to read.")
            shown = ImageOps.exif_transpose(sent).convert("RGB")
    except NoPicture:
        raise
    except Exception as error:   # noqa: BLE001 - whatever a broken file makes Pillow say
        raise NoPicture("That is no picture we can open: a JPEG or a PNG.") from error
    shown.thumbnail((constants.PICTURE_SIDE, constants.PICTURE_SIDE))
    band = max(24, shown.width // 28)
    out = Image.new("RGB", (shown.width, shown.height + band), "white")
    out.paste(shown, (0, 0))
    ImageDraw.Draw(out).text((band // 3, shown.height + band // 6), f"{constants.COPY_FOR}, {today:%Y-%m-%d}", fill="black", font=ImageFont.load_default(band * 2 // 3))
    written = io.BytesIO()
    out.save(written, "JPEG", quality=88)
    return written.getvalue()


class PictureMethod(Method):
    key, name, gives = "picture", "A picture of the document", Proof.IDENTITY

    def take(self, upload, case) -> Answer:
        """What the person sent; the one before it is over with it."""
        if upload.size > constants.EVIDENCE_MB * 1024 * 1024:
            return Answer(False, f"A picture is at most {constants.EVIDENCE_MB} MB.")
        try:
            data = clean(upload.read(), timezone.localdate())
        except NoPicture as refused:
            return Answer(False, str(refused))
        document.remove(case.evidence.all())
        return Answer(None, "The picture is here. It is deleted once it is decided on.", {"paper": document.keep(case, data, "image/jpeg").pk})

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        """What the operator read on it."""
        return person.read(given, Proof.SEEN, case.youngest)
