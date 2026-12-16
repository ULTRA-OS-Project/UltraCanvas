"""ULTRA OS News: what is read and what is done to a post.

`card` is a post as the JSON service gives it (the desktop's widget reads
it), `atom` the Atom document of the live posts; `save`, `publish`,
`unpublish` and `delete` are the operator's, each written to the audit log.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
from xml.sax.saxutils import escape

from django.conf import settings
from django.db.models import Max
from django.utils import timezone
from django.utils.text import slugify

from ..store.services import audit
from .models import Post

FEED_TITLE = "ULTRA OS News"
MAX_LIMIT = 50


def _iso(when) -> str:
    return when.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if when else ""


def card(post: Post) -> dict:
    return {
        "id": post.pk,
        "slug": post.slug,
        "title": post.title,
        "summary": post.summary,
        "category": post.category,
        "category_name": post.get_category_display(),
        "pinned": post.pinned,
        "published": _iso(post.published_at),
        "expires": _iso(post.expires_at),
        "updated": _iso(post.updated),
        "url": settings.BASE_URL + post.get_absolute_url(),
        "link": post.read_more_url(),
    }


def live(category: str = "", limit: int = 20):
    posts = Post.objects.live()
    if category:
        posts = posts.filter(category=category)
    return list(posts[:max(1, min(limit, MAX_LIMIT))])


def version_tag() -> str:
    """What changes whenever any list could: the newest edit, the number of
    posts, and the minute - a scheduled post or an end comes with no edit.
    The JSON service's ETag, so the desktops asking every half hour are
    answered "not modified" most of the time."""
    newest = Post.objects.aggregate(newest=Max("updated"))["newest"]
    now = timezone.now()
    raw = f"{newest.isoformat() if newest else ''}|{Post.objects.count()}|{now:%Y%m%d%H%M}"
    return '"' + hashlib.sha256(raw.encode()).hexdigest()[:20] + '"'


def feed(category: str = "", limit: int = 20) -> dict:
    posts = live(category, limit)
    return {
        "title": FEED_TITLE,
        "link": settings.BASE_URL + "/news/",
        "updated": _iso(max((p.updated for p in posts), default=None)),
        "posts": [card(p) for p in posts],
    }


def atom(limit: int = 20) -> str:
    posts = live("", limit)
    base = settings.BASE_URL
    updated = _iso(max((p.updated for p in posts), default=None)) or _iso(timezone.now())
    lines = ['<?xml version="1.0" encoding="utf-8"?>',
             '<feed xmlns="http://www.w3.org/2005/Atom">',
             f"<title>{escape(FEED_TITLE)}</title>",
             f'<link rel="alternate" type="text/html" href="{escape(base)}/news/"/>',
             f'<link rel="self" type="application/atom+xml" href="{escape(base)}/news/feed.atom"/>',
             f"<id>{escape(base)}/news/</id>",
             f"<updated>{updated}</updated>"]
    for post in posts:
        lines += ["<entry>",
                  f"<title>{escape(post.title)}</title>",
                  f'<link rel="alternate" type="text/html" href="{escape(post.read_more_url())}"/>',
                  f"<id>{escape(base + post.get_absolute_url())}</id>",
                  f"<published>{_iso(post.published_at)}</published>",
                  f"<updated>{_iso(post.updated)}</updated>",
                  f'<category term="{escape(post.category)}" label="{escape(post.get_category_display())}"/>',
                  f"<summary>{escape(post.summary)}</summary>",
                  f"<author><name>{escape(post.author_name or FEED_TITLE)}</name></author>",
                  "</entry>"]
    lines.append("</feed>")
    return "\n".join(lines) + "\n"


def unique_slug(title: str, exclude_pk=None) -> str:
    base = slugify(title)[:70] or "post"
    slug, n = base, 2
    while Post.objects.filter(slug=slug).exclude(pk=exclude_pk).exists():
        slug, n = f"{base}-{n}", n + 1
    return slug


def save(post: Post, actor) -> Post:
    new = post.pk is None
    if not post.slug:
        post.slug = unique_slug(post.title, post.pk)
    if new:
        post.author = actor if getattr(actor, "pk", None) else None
        post.author_name = getattr(actor, "display_name", "") or str(actor or "")
    post.save()
    audit(actor, "news.create" if new else "news.edit", "news", post.slug, title=post.title)
    return post


def publish(post: Post, actor, when=None) -> None:
    post.published_at = when or timezone.now()
    post.save(update_fields=["published_at", "updated"])
    audit(actor, "news.publish", "news", post.slug, at=_iso(post.published_at))


def unpublish(post: Post, actor) -> None:
    post.published_at = None
    post.save(update_fields=["published_at", "updated"])
    audit(actor, "news.unpublish", "news", post.slug)


def delete(post: Post, actor) -> None:
    slug, title = post.slug, post.title
    post.delete()
    audit(actor, "news.delete", "news", slug, title=title)
