"""The storage offers, and what a person bought of them.

Version: 0.1.0
"""

from __future__ import annotations

from decimal import Decimal

from django.core.validators import MaxValueValidator, MinValueValidator
from django.db import models
from django.utils import timezone

from ..billing.models import Order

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


class StoragePlan(models.Model):
    """One offer: so much storage, for a price a month, a price a year, or
    both. The operator's to add, to price and to switch off; the size is
    what the offer is known by and is not changed afterwards."""

    gigabytes = models.PositiveIntegerField(unique=True, validators=[MinValueValidator(1), MaxValueValidator(MAX_GIGABYTES)],
                                            help_text="All the storage of the account while this is paid for, the free amount included.")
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
        return size_text(self.gigabytes)

    def price(self, pricing: str) -> Decimal | None:
        """The price of a listing's pricing model, "monthly" or "yearly"."""
        return {"monthly": self.monthly, "yearly": self.yearly}.get(pricing)


class StoragePurchase(models.Model):
    """What an order bought, as the offer had it then: a subscription keeps
    its amount and its price (the order's) whatever becomes of the offer."""

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="storage")
    gigabytes = models.PositiveIntegerField()

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.name} ({self.order.status})"

    @property
    def name(self) -> str:
        return size_text(self.gigabytes)

    @property
    def lasts(self) -> bool:
        """Whether the account has it today."""
        return self.order.valid_until is not None and self.order.valid_until >= timezone.localdate()

    @property
    def renews(self) -> bool:
        return self.order.subscription_status in RENEWED
