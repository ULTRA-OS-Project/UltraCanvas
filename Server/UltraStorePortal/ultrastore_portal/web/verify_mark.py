"""The mark of what UltraVerify confirmed ({% load portal_verify %}):

    {% verified_mark publisher %}   "Confirmed company", linked to its public page;
                                    nothing for anybody else
    {% verified_badge publisher %}  the same without the link, inside a card that is one
    {% for review in page|checked_people %}
                                    reviews with `checked_mark` ({"mark", "url"}) where the writer is an
                                    adult who wants it and signs with the name that was checked

With UltraVerify on (`verify_on`) the shops show this mark and not their own
"Verified", which only ever meant that a VAT id was typed in.

That somebody has no mark says nothing about them, and no page says so.

Version: 0.2.0 - checked_people
Version: 0.1.0
"""

from __future__ import annotations

from django import template
from django.utils.html import format_html

from ..store import verification
from ..verify import people

register = template.Library()


@register.simple_tag
def verified_mark(publisher):
    shown = verification.mark_of(publisher)
    if shown is None:
        return ""
    return format_html('<a class="verify-mark" href="{}" title="What was checked, and when">&#10003; {}</a>', shown["url"], shown["mark"])


@register.simple_tag
def verified_badge(publisher):
    """The same where the whole card is a link already: without one of its own."""
    shown = verification.mark_of(publisher)
    return format_html('<span class="verify-mark">&#10003; {}</span>', shown["mark"]) if shown is not None else ""


@register.filter
def checked_people(reviews):
    rows = list(reviews)
    marks = people.marks_of((row.author_id, row.name) for row in rows)
    for row in rows:
        row.checked_mark = marks.get((row.author_id, row.name))
    return rows
