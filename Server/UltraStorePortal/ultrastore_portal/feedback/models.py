"""The feedback records.

The products an item can be about (every ULTRA OS app, the framework and
each library; an internal tool is flagged and offered to nobody outside),
the items - an error report, a feature wish, a proposal for an app or a
service, a programming inquiry - with their thread (the comments, the
team's internal notes, every status change as an entry of its own), the
votes, who follows what, up to which entry each person has read an item,
the attachments' records (the bytes are files under FEEDBACK_DIR), the
standard replies, and whether a person wants the team's answers mailed.

A person is the portal's own account: an item names its author's row, and
the address an answer is mailed to is the account's, read when the mail is
written - no copy of it is kept here. What others read beside a person's
words (`author_name`) is written down with the words.
"""

from __future__ import annotations

import secrets

from django.conf import settings
from django.db import models
from django.utils import timezone


class Product(models.Model):
    """What an item can be about: "app.texter", "lib.ultranet"."""

    product_id = models.CharField(max_length=80, unique=True)
    name = models.CharField(max_length=120)
    kind = models.CharField(max_length=16)              # app, library
    description = models.CharField(max_length=300, blank=True)
    icon = models.CharField(max_length=80, blank=True)  # the name of its picture under media/appicon
    internal = models.BooleanField(default=False)       # a tool of the team's: not offered in the form
    retired = models.BooleanField(default=False)        # no longer shipped: off the form, still on its items
    components = models.JSONField(default=list, blank=True)   # the parts a report can name
    assignee = models.CharField(max_length=120, blank=True)   # who new items about it go to

    class Meta:
        ordering = ["product_id"]

    def __str__(self) -> str:
        return self.product_id


class Item(models.Model):
    kind = models.CharField(max_length=16)
    product = models.CharField(max_length=80, blank=True)      # a Product's id, "other", or nothing
    product_other = models.CharField(max_length=120, blank=True)
    component = models.CharField(max_length=120, blank=True)
    title = models.CharField(max_length=200)
    body = models.TextField(blank=True)
    fields = models.JSONField(default=dict, blank=True)        # the form's own questions, by name
    private = models.BooleanField(default=False)
    status = models.CharField(max_length=16, default="new")
    priority = models.CharField(max_length=16, blank=True)
    assignee = models.CharField(max_length=120, blank=True)
    release_target = models.CharField(max_length=40, blank=True)
    duplicate_of = models.ForeignKey("self", null=True, blank=True, on_delete=models.SET_NULL, related_name="duplicates")
    author = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="feedback_items")
    author_name = models.CharField(max_length=80)
    votes = models.PositiveIntegerField(default=0)             # how many Vote rows there are
    comments = models.PositiveIntegerField(default=0)          # how many comment entries
    created_at = models.DateTimeField(default=timezone.now)
    updated_at = models.DateTimeField(default=timezone.now)
    team_activity_at = models.DateTimeField(null=True, blank=True)
    language = models.CharField(max_length=16, blank=True)     # the language the sender's app spoke

    class Meta:
        indexes = [
            models.Index(fields=["private", "kind", "status"], name="feedback_item_listing"),
            models.Index(fields=["author", "created_at"], name="feedback_item_author"),
        ]

    def __str__(self) -> str:
        return f"{self.pk}: {self.title}"


def _public_id() -> str:
    return secrets.token_urlsafe(12)


def _secret() -> str:
    return secrets.token_urlsafe(32)


class Help(models.Model):
    """What a conversation has beside its item (kind "support",
    conversations.py): what it is about, how it came, and where somebody
    without an account reads it."""

    APP, PAGE, TEAM, MAIL = "app", "page", "team", "mail"

    item = models.OneToOneField(Item, on_delete=models.CASCADE, related_name="help")
    public_id = models.CharField(max_length=32, unique=True, default=_public_id, editable=False)
    secret = models.CharField(max_length=64, default=_secret, editable=False)
    about_kind = models.CharField(max_length=16, blank=True)
    about_ref = models.CharField(max_length=130, blank=True)
    channel = models.CharField(max_length=16, default=APP)     # the application, the help page, the team wrote first, or a mail
    mailbox = models.CharField(max_length=16, blank=True, db_index=True)     # of a mail: to which (settings.MAILBOXES)
    email = models.EmailField(blank=True, db_index=True)       # of somebody without an account; an account's is the account's
    confirmed_at = models.DateTimeField(null=True, blank=True)
    waiting_since = models.DateTimeField(null=True, blank=True, db_index=True)   # for the team
    solved_at = models.DateTimeField(null=True, blank=True)
    continues = models.ForeignKey(Item, null=True, blank=True, on_delete=models.SET_NULL, related_name="continued")
    opened_id = models.CharField(max_length=40, blank=True)    # who of the team looked last, and when
    opened_name = models.CharField(max_length=120, blank=True)
    opened_at = models.DateTimeField(null=True, blank=True)
    emptied_at = models.DateTimeField(null=True, blank=True)   # when the words were no longer kept

    class Meta:
        verbose_name_plural = "help"

    def __str__(self) -> str:
        return f"help {self.item_id}"


class Mailbox(models.Model):
    """How far a support mailbox was read (mailboxes.py)."""

    name = models.CharField(max_length=16, unique=True)
    uid_validity = models.PositiveBigIntegerField(default=0)   # the mail server's: another one, and its numbers begin anew
    last_uid = models.PositiveBigIntegerField(default=0)
    read_at = models.DateTimeField(null=True, blank=True)
    trouble = models.CharField(max_length=200, blank=True)     # why it could not be read the last time

    class Meta:
        verbose_name_plural = "mailboxes"

    def __str__(self) -> str:
        return self.name


class Mail(models.Model):
    """A mail of a conversation, one that came or one that was sent: what
    holds an answer to what it answers, and keeps one from being taken twice."""

    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="mails")
    key = models.CharField(max_length=64, unique=True)         # of its Message-ID
    message_id = models.CharField(max_length=255, blank=True)
    sent = models.BooleanField(default=False)
    at = models.DateTimeField(default=timezone.now)

    def __str__(self) -> str:
        return f"mail {self.pk} of {self.item_id}"


class Entry(models.Model):
    """One entry of an item's thread: a comment (anyone who may read the
    item), a note (the team, for the team) or a status (a change of status,
    written by the service; its body is the new status)."""

    COMMENT, NOTE, STATUS = "comment", "note", "status"

    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="entries")
    kind = models.CharField(max_length=16)
    author = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="feedback_entries")
    author_name = models.CharField(max_length=120)
    staff = models.BooleanField(default=False)                 # written by the team; `operator` says who
    operator = models.CharField(max_length=120, blank=True)    # the operator's id; nothing for the staff token
    body = models.TextField()
    created_at = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["id"]
        indexes = [models.Index(fields=["author", "kind", "created_at"], name="feedback_entry_author")]

    def __str__(self) -> str:
        return f"{self.kind} on {self.item_id}"


class Vote(models.Model):
    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="vote_rows")
    user = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="feedback_votes")

    class Meta:
        constraints = [models.UniqueConstraint(fields=["item", "user"], name="feedback_vote_once")]


class Follow(models.Model):
    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="follow_rows")
    user = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="feedback_follows")

    class Meta:
        constraints = [models.UniqueConstraint(fields=["item", "user"], name="feedback_follow_once")]


class Seen(models.Model):
    """Up to which entry a person has read an item. What is read is counted
    by the thread's entries, not by the clock: an answer written in the
    second a person last looked is still news."""

    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="seen_rows")
    user = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="feedback_seen")
    entry_id = models.BigIntegerField(default=0)

    class Meta:
        constraints = [models.UniqueConstraint(fields=["item", "user"], name="feedback_seen_once")]


class Attachment(models.Model):
    """A screenshot, a log. The name is part of the report; the bytes are a
    file under FEEDBACK_DIR by their hash, read by the author and the team."""

    item = models.ForeignKey(Item, on_delete=models.CASCADE, related_name="attachments")
    name = models.CharField(max_length=120)
    media_type = models.CharField(max_length=120)
    size = models.BigIntegerField()
    sha256 = models.CharField(max_length=64)
    author = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    created_at = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["id"]

    def __str__(self) -> str:
        return self.name


class Reply(models.Model):
    """A standard reply: a text the team sends with one click and the
    status the item takes with it. `body` is the English text, `texts` the
    same in other languages by language tag; `kinds` empty: every kind but
    Help."""

    reply_id = models.CharField(max_length=40, unique=True)
    title = models.CharField(max_length=120)
    body = models.TextField()
    status = models.CharField(max_length=16, blank=True)
    kinds = models.JSONField(default=list, blank=True)
    position = models.IntegerField(default=0)
    texts = models.JSONField(default=dict, blank=True)
    shown = models.BooleanField("may be shown", default=False, help_text="Offered to a person whose question has its words, before they send it.")

    class Meta:
        ordering = ["position", "title"]
        verbose_name_plural = "replies"

    def __str__(self) -> str:
        return self.reply_id


class Preference(models.Model):
    """What a person chose: whether the team's answers are also mailed. No
    row: they are."""

    user = models.OneToOneField(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="feedback_preference")
    mail = models.BooleanField(default=True)

    def __str__(self) -> str:
        return f"{self.user_id}: mail {'on' if self.mail else 'off'}"
