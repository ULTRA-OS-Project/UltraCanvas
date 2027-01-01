"""What people say about an app: a rating of one to five stars, a few words
if they like, the publisher's answer, and who found it helpful.

One review per account and app; its writer changes it or takes it back. The
shops' products have reviews of their own, one per order (shops/models.py
Review): there an order says who may write, here an account does, because
nobody orders a free app.

Version: 0.1.0
"""

from __future__ import annotations

from django.conf import settings
from django.core.validators import MaxValueValidator, MinValueValidator
from django.db import models

from ..store.models import App


class AppReview(models.Model):
    app = models.ForeignKey(App, on_delete=models.CASCADE, related_name="app_reviews")
    # An account is never deleted, only emptied (accounts/closure.py): its review stays, without the name.
    author = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.PROTECT, related_name="app_reviews")
    rating = models.PositiveSmallIntegerField(validators=[MinValueValidator(1), MaxValueValidator(5)])
    title = models.CharField(max_length=120, blank=True)
    text = models.TextField(max_length=4000, blank=True)
    name = models.CharField(max_length=60, help_text="How the writer signs, for everybody to read.")
    version = models.CharField(max_length=40, blank=True, help_text="The app's newest release when it was written.")
    bought = models.BooleanField(default=False, help_text="The account had bought the app when it was written.")
    helpful = models.PositiveIntegerField(default=0, editable=False)
    reply = models.TextField(max_length=2000, blank=True)
    replied_at = models.DateTimeField(null=True, blank=True)
    # The operator's: a review that is no review is taken off the page, with the reason its writer reads.
    removed_at = models.DateTimeField(null=True, blank=True, db_index=True, editable=False)
    removed_reason = models.CharField(max_length=300, blank=True, editable=False)
    created = models.DateTimeField(auto_now_add=True, db_index=True)
    edited_at = models.DateTimeField(null=True, blank=True, editable=False)

    class Meta:
        ordering = ["-created", "-id"]
        constraints = [models.UniqueConstraint(fields=["app", "author"], name="one_review_per_account")]

    def __str__(self) -> str:
        return f"{self.app.name}: {self.rating} of 5 by {self.name}"

    @property
    def target(self) -> str:
        """How a report and the audit log name it."""
        return f"{self.app.app_id}/{self.pk}"

    @property
    def written(self):
        return self.edited_at or self.created

    @property
    def initials(self) -> str:
        words = self.name.split()
        return "".join(word[0] for word in (words[:1] + words[-1:] if len(words) > 1 else words)).upper()

    @property
    def tint(self) -> int:
        """Which of the design's three colours the writer's mark has: the
        same one on every page."""
        return self.author_id % 3


class Helpful(models.Model):
    """One account found one review helpful."""

    review = models.ForeignKey(AppReview, on_delete=models.CASCADE, related_name="votes")
    user = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="+")

    class Meta:
        constraints = [models.UniqueConstraint(fields=["review", "user"], name="helpful_once")]
