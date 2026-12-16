"""ULTRA OS News: one row per post.

A post is a draft until it is given a publication time (`published_at`);
a time still to come makes it scheduled - it appears by itself when the time
is there, with nothing to run. A post can carry an end (`expires_at`): a
maintenance window or an event is taken off the lists once it is over, and
stays readable at its own address. A pinned post comes first in every list
while it is live.

A post has pictures (`PostImage`), uploaded by the staff and converted like
the store's (store/pictures.py: a WebP master and WebP / AVIF variants, the
upload itself never published). One of them can be its **cover** - on top
of its page, in the feeds and beside a pinned post in the desktop's widget;
any of them can stand in the text on a line of its own:

    ![A caption](picture:12)

Version: 0.2.0
"""

from __future__ import annotations

import secrets

from django.conf import settings
from django.db import models
from django.db.models.signals import post_delete
from django.dispatch import receiver
from django.urls import reverse
from django.utils import timezone

from ..store import pictures


class PostQuerySet(models.QuerySet):
    def live(self, now=None):
        """What everybody reads: published, the time come, not yet over;
        pinned first, then the newest."""
        now = now or timezone.now()
        return (self.filter(published_at__isnull=False, published_at__lte=now)
                .exclude(expires_at__isnull=False, expires_at__lte=now)
                .order_by("-pinned", "-published_at", "-id"))

    def readable(self, now=None):
        """What has an address of its own: published and the time come,
        over or not."""
        now = now or timezone.now()
        return self.filter(published_at__isnull=False, published_at__lte=now)


class Post(models.Model):
    ANNOUNCEMENT, RELEASE, UPDATE, SECURITY, EVENT, COMMUNITY = "announcement", "release", "update", "security", "event", "community"
    CATEGORIES = [
        (ANNOUNCEMENT, "Announcement"),
        (RELEASE, "Release"),
        (UPDATE, "Update"),
        (SECURITY, "Security"),
        (EVENT, "Event"),
        (COMMUNITY, "Community"),
    ]

    slug = models.SlugField(max_length=80, unique=True, help_text="The post's address: /news/<slug>/. Not changed once published.")
    title = models.CharField(max_length=160)
    summary = models.CharField(max_length=400, help_text="One or two sentences: what the widget and the lists show under the title.")
    body = models.TextField(blank=True, help_text="The whole post, as plain text; an empty line starts a paragraph.")
    category = models.CharField(max_length=16, choices=CATEGORIES, default=ANNOUNCEMENT, db_index=True)
    link = models.URLField(blank=True, help_text="Where *Read more* leads instead of the post's own page: a release's notes, an event's site. Empty: the post's page.")
    pinned = models.BooleanField(default=False, help_text="First in every list while it is live.")
    published_at = models.DateTimeField(null=True, blank=True, db_index=True,
                                        help_text="Empty: a draft. A time to come: published by itself then.")
    expires_at = models.DateTimeField(null=True, blank=True, help_text="Off the lists from then on (still at its address). Empty: never.")
    author = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    author_name = models.CharField(max_length=120, blank=True)
    created = models.DateTimeField(auto_now_add=True)
    updated = models.DateTimeField(auto_now=True, db_index=True)

    cover = models.ForeignKey("PostImage", null=True, blank=True, on_delete=models.SET_NULL, related_name="+",
                              help_text="The picture on top of the post's page, in the feeds and beside a pinned post in the widget.")
    objects = PostQuerySet.as_manager()

    class Meta:
        ordering = ["-pinned", "-published_at", "-id"]

    def __str__(self) -> str:
        return self.title

    def get_absolute_url(self) -> str:
        return reverse("news:post", args=[self.slug])

    @property
    def state(self) -> str:
        """draft, scheduled, live or ended - as the operator's list shows it."""
        now = timezone.now()
        if self.published_at is None:
            return "draft"
        if self.published_at > now:
            return "scheduled"
        if self.expires_at is not None and self.expires_at <= now:
            return "ended"
        return "live"

    @property
    def is_readable(self) -> bool:
        return self.published_at is not None and self.published_at <= timezone.now()

    def read_more_url(self) -> str:
        return self.link or settings.BASE_URL + self.get_absolute_url()


def image_path(image: "PostImage", file_name: str) -> str:
    return f"news/{secrets.token_hex(6)}.{file_name.rsplit('.', 1)[-1].lower()}"


class PostImage(models.Model):
    """A picture of a post: its cover, or one shown in its text."""

    post = models.ForeignKey(Post, on_delete=models.CASCADE, related_name="images")
    image = models.ImageField(upload_to=image_path)
    variants = models.JSONField(default=dict, blank=True, editable=False)   # store/pictures.py
    caption = models.CharField(max_length=200, blank=True, help_text="Read out in place of the picture, and shown under it in the text.")
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["id"]

    def __str__(self) -> str:
        return self.caption or f"picture {self.pk}"

    def save(self, *args, **kwargs) -> None:
        super().save(*args, **kwargs)
        pictures.prepare(self, "image", "variants", pictures.PICTURE)

    @property
    def picture(self) -> pictures.Picture:
        return pictures.Picture(self.image, self.variants)

    @property
    def markup(self) -> str:
        """The line that puts it in the text."""
        return f"![{self.caption}](picture:{self.pk})"


@receiver(post_delete, sender=PostImage)
def picture_files_removed(sender, instance: PostImage, **kwargs) -> None:
    """A picture removed takes its file and its variants along."""
    pictures.remove_files(instance.variants)
    if instance.image:
        instance.image.delete(save=False)
