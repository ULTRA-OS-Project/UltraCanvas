"""The storage offers, what a person bought of them, and what an account
keeps: the folders and files as the person sees them (StoredItem), and the
objects in the storage behind the files (StoredContent), and the files that
somebody without an account may fetch (SharedFile).

Version: 0.5.0 - an offer has a name
Version: 0.4.0 - AccountStorage
Version: 0.3.0 - SharedFile
Version: 0.2.0 - StoredItem, StoredContent
Version: 0.1.0
"""

from __future__ import annotations

import hashlib
import secrets
from decimal import Decimal

from django.conf import settings
from django.core.validators import MaxValueValidator, MinValueValidator
from django.db import models
from django.utils import timezone

from ..billing.models import Order
from .objects import PREFIX, new_key

GIGABYTE = 1024 ** 3
MAX_GIGABYTES = 1_000_000
RENEWED = ("active", "failing")   # an order's subscription_status while the provider goes on taking money for it


def size_text(gigabytes) -> str:
    """An amount as a person reads it: 0.5 GB, 100 GB, 2 TB."""
    value = Decimal(gigabytes)
    unit = "GB"
    if value >= 1024 and value % 1024 == 0:
        value, unit = value / 1024, "TB"
    return f"{value.normalize():f} {unit}"


def _named(title: str, gigabytes) -> str:
    """An offer as an invoice names it: "Basic, 100 GB", or its size alone."""
    return f"{title}, {size_text(gigabytes)}" if title else size_text(gigabytes)


class StoragePlan(models.Model):
    """One offer: so much storage, for a price a month, a price a year, or
    both. The operator's to add, to name, to price and to switch off; the
    size is what the offer is known by and is not changed afterwards."""

    gigabytes = models.PositiveIntegerField(unique=True, validators=[MinValueValidator(1), MaxValueValidator(MAX_GIGABYTES)],
                                            help_text="All the storage of the account while this is paid for, the free amount included.")
    title = models.CharField("name", max_length=40, blank=True, help_text="Such as Basic; empty: its size is its name.")
    monthly = models.DecimalField("price a month", max_digits=9, decimal_places=2, null=True, blank=True)
    yearly = models.DecimalField("price a year", max_digits=9, decimal_places=2, null=True, blank=True)
    active = models.BooleanField("offered", default=True, help_text="Switched off it is not sold any more; who has it keeps it.")
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["gigabytes"]

    def __str__(self) -> str:
        return self.name

    @property
    def name(self) -> str:
        return _named(self.title, self.gigabytes)

    @property
    def size(self) -> str:
        return size_text(self.gigabytes)

    def price(self, pricing: str) -> Decimal | None:
        """The price of a listing's pricing model, "monthly" or "yearly"."""
        return {"monthly": self.monthly, "yearly": self.yearly}.get(pricing)


class StoragePurchase(models.Model):
    """What an order bought, as the offer had it then: a subscription keeps
    its amount, its name and its price (the order's) whatever becomes of the
    offer."""

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="storage")
    gigabytes = models.PositiveIntegerField()
    title = models.CharField(max_length=40, blank=True)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.name} ({self.order.status})"

    @property
    def name(self) -> str:
        return _named(self.title, self.gigabytes)

    @property
    def lasts(self) -> bool:
        """Whether the account has it today."""
        return self.order.valid_until is not None and self.order.valid_until >= timezone.localdate()

    @property
    def renews(self) -> bool:
        return self.order.subscription_status in RENEWED


class AccountStorage(models.Model):
    """What the operator decided for one account (accounts.py). Most accounts
    have no row: they have what everybody has, and what they pay for."""

    user = models.OneToOneField(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="own_storage")
    gigabytes = models.DecimalField(max_digits=9, decimal_places=2, null=True, help_text="In the place of the free amount; empty: the free amount.")
    until = models.DateField(null=True, help_text="The last day of that amount; empty: for good.")
    stopped = models.DateTimeField(null=True, help_text="Since when the account stores nothing new.")
    because = models.CharField(max_length=200, blank=True, help_text="Why it is stopped; the person reads it.")

    class Meta:
        ordering = ["pk"]

    def __str__(self) -> str:
        return f"the storage of account {self.user_id}"

    @property
    def amount(self) -> Decimal | None:
        """The account's own amount today, None when it has none."""
        return self.gigabytes if self.until is None or self.until >= timezone.localdate() else None


class StoredContent(models.Model):
    """One object in the storage (objects.py) and what the portal knows of
    it. Its name there is by chance; whose it is stands here alone.

    `uploading`: a link to store it was handed out, and its size counts from
    then on. `kept`: it is there, and is the content of a StoredItem.
    `gone`: nobody's any more; the row stays until the storage has deleted
    the object and the link that could put it there again has run out
    (files.sweep)."""

    UPLOADING, KEPT, GONE = "uploading", "kept", "gone"
    COUNTED = (UPLOADING, KEPT)   # held against the account's limit

    key = models.CharField(max_length=40, unique=True, default=new_key, editable=False)
    user = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, on_delete=models.SET_NULL, related_name="stored_contents")
    size = models.PositiveBigIntegerField()
    state = models.CharField(max_length=10, default=UPLOADING, choices=[(UPLOADING, "being uploaded"), (KEPT, "kept"), (GONE, "to be deleted")])
    folder = models.ForeignKey("StoredItem", null=True, on_delete=models.SET_NULL, related_name="+", help_text="Where an upload is to go; empty: the top.")
    name = models.CharField(max_length=255, blank=True)
    slot = models.CharField(max_length=64, db_index=True, help_text="StoredItem.slot of the place an upload is to go to.")
    modified = models.DateTimeField(null=True, help_text="The file's own date, when the application said it.")
    created = models.DateTimeField(default=timezone.now)
    link_until = models.DateTimeField(help_text="When the link to store it runs out.")

    class Meta:
        ordering = ["pk"]
        indexes = [models.Index(fields=["user", "state"]), models.Index(fields=["state", "link_until"])]

    def __str__(self) -> str:
        return f"{self.key} ({self.state})"

    @property
    def object_key(self) -> str:
        return PREFIX + self.key


class StoredItem(models.Model):
    """A folder or a file of an account, by its name in the folder it is in."""

    user = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="stored_items")
    folder = models.ForeignKey("self", null=True, on_delete=models.CASCADE, related_name="items", help_text="Empty: the top.")
    name = models.CharField(max_length=255)
    slot = models.CharField(max_length=64, unique=True)
    is_folder = models.BooleanField(default=False)
    content = models.OneToOneField(StoredContent, null=True, on_delete=models.PROTECT, related_name="item")
    modified = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["pk"]

    def __str__(self) -> str:   # no name of a person's file in the admin site or a log
        return f"{'folder' if self.is_folder else 'file'} {self.pk}"

    @staticmethod
    def slot_of(user_id: int, folder_id: int | None, name: str) -> str:
        """A place in an account's tree as one value to hold unique: two
        names that differ only in case are two files, whatever a database
        thinks of them, and the top has no row a constraint could name."""
        return hashlib.sha256(f"{user_id}/{folder_id or 0}/{name}".encode()).hexdigest()


def new_word() -> str:
    return secrets.token_urlsafe(32)


class SharedFile(models.Model):
    """A file whoever says its word may fetch, without an account
    (sharing.py). It goes with the file."""

    word = models.CharField(max_length=43, unique=True, default=new_word, editable=False)
    item = models.OneToOneField(StoredItem, on_delete=models.CASCADE, related_name="shared")
    created = models.DateTimeField(default=timezone.now)
    fetched = models.PositiveIntegerField(default=0, help_text="How often a link to it was handed out.")
    last_fetched = models.DateTimeField(null=True)
    stopped = models.DateTimeField(null=True, help_text="Since when the operator lets nobody fetch it.")
    because = models.CharField(max_length=200, blank=True)

    class Meta:
        ordering = ["pk"]

    def __str__(self) -> str:   # not the word: whoever reads it has the file
        return f"shared file {self.pk}"
