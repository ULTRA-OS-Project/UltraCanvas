"""ULTRA OS News: what is read and what is done to a post.

`card` is a post as the JSON service gives it (the desktop's widget reads
it), `atom` the Atom document of the live posts; `save`, `publish`,
`unpublish` and `delete` are the operator's, each written to the audit log,
and so are `add_picture`, `remove_picture` and `set_cover`. `blocks` is a
post's text as its page shows it: paragraphs, and the pictures standing on a
line of their own (`![caption](picture:12)`).

Version: 0.2.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
import re
from xml.sax.saxutils import escape

from django.conf import settings
from django.db.models import Max
from django.utils import timezone
from django.utils.text import slugify

from ..store.services import audit
from .models import Post, PostImage

FEED_TITLE = "ULTRA OS News"
MAX_LIMIT = 50


def iso(when) -> str:
    return when.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if when else ""


# A picture in the text: a line of its own, `![caption](picture:12)`.
PICTURE_LINE = re.compile(r"^!\[([^\]\n]*)\]\(picture:(\d+)\)$")


def absolute(url: str) -> str:
    return settings.BASE_URL + url if url.startswith("/") else url


def picture_card(image: PostImage | None) -> dict | None:
    """A picture as the services give it: the largest file (`url`), one
    for a list or an editor (`thumb`, 320 px wide) and one for a small
    place such as the widget (`small`, 144 px), all WebP; its size, its
    caption and the line that puts it in the text."""
    if image is None:
        return None
    picture = image.picture
    return {
        "id": image.pk,
        "caption": image.caption,
        "width": picture.width,
        "height": picture.height,
        "url": absolute(picture.largest()),
        "thumb": absolute(picture.best(320)),
        "small": absolute(picture.best(144)),
        "markup": image.markup,
    }


def blocks(post: Post) -> list[dict]:
    """The post's text as its page draws it: {"kind": "text", "text"} for a
    paragraph (an empty line starts the next), {"kind": "picture", "image",
    "caption"} for a picture line - one of this post's pictures; a line
    naming another is left out."""
    images = {image.pk: image for image in post.images.all()}
    out, lines = [], []

    def flush():
        text = "\n".join(lines).strip()
        if text:
            out.append({"kind": "text", "text": text})
        lines.clear()

    for line in post.body.replace("\r\n", "\n").split("\n"):
        match = PICTURE_LINE.match(line.strip())
        if match:
            flush()
            image = images.get(int(match.group(2)))
            if image is not None:
                out.append({"kind": "picture", "image": image, "caption": match.group(1).strip() or image.caption})
        elif not line.strip():
            flush()
        else:
            lines.append(line)
    flush()
    return out


def card(post: Post) -> dict:
    return {
        "id": post.pk,
        "slug": post.slug,
        "title": post.title,
        "summary": post.summary,
        "category": post.category,
        "category_name": post.get_category_display(),
        "pinned": post.pinned,
        "published": iso(post.published_at),
        "expires": iso(post.expires_at),
        "updated": iso(post.updated),
        "url": settings.BASE_URL + post.get_absolute_url(),
        "link": post.read_more_url(),
        "image": picture_card(post.cover),
    }


def live(category: str = "", limit: int = 20):
    posts = Post.objects.live().select_related("cover")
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
        "updated": iso(max((p.updated for p in posts), default=None)),
        "posts": [card(p) for p in posts],
    }


def atom(limit: int = 20) -> str:
    posts = live("", limit)
    base = settings.BASE_URL
    updated = iso(max((p.updated for p in posts), default=None)) or iso(timezone.now())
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
                  f"<published>{iso(post.published_at)}</published>",
                  f"<updated>{iso(post.updated)}</updated>",
                  f'<category term="{escape(post.category)}" label="{escape(post.get_category_display())}"/>',
                  f"<summary>{escape(post.summary)}</summary>",
                  *([f'<link rel="enclosure" type="image/webp" href="{escape(absolute(post.cover.picture.largest()))}"/>']
                    if post.cover else []),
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
    audit(actor, "news.publish", "news", post.slug, at=iso(post.published_at))


def unpublish(post: Post, actor) -> None:
    post.published_at = None
    post.save(update_fields=["published_at", "updated"])
    audit(actor, "news.unpublish", "news", post.slug)


def delete(post: Post, actor) -> None:
    slug, title = post.slug, post.title
    post.delete()
    audit(actor, "news.delete", "news", slug, title=title)


def add_picture(post: Post, upload, caption: str, actor) -> PostImage:
    """An uploaded picture (checked already: web/forms.check_image) made
    one of the post's."""
    image = PostImage.objects.create(post=post, image=upload, caption=caption.strip()[:200])
    audit(actor, "news.picture.add", "news", post.slug, picture=image.pk)
    return image


def remove_picture(image: PostImage, actor) -> None:
    """A picture removed; a cover it was leaves the post without one, a line
    naming it in the text shows nothing."""
    post, pk = image.post, image.pk
    image.delete()
    if post.cover_id == pk:
        Post.objects.filter(pk=post.pk).update(cover=None, updated=timezone.now())
    audit(actor, "news.picture.remove", "news", post.slug, picture=pk)


def set_cover(post: Post, image: PostImage | None, actor) -> None:
    if (image.pk if image else None) == post.cover_id:
        return
    post.cover = image
    post.save(update_fields=["cover", "updated"])
    audit(actor, "news.cover", "news", post.slug, picture=image.pk if image else None)
