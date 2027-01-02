"""The plans the operator offers, and what a person bought of them."""

from __future__ import annotations

from decimal import Decimal

from django.db import models
from django.utils import timezone

from ..billing.models import Order
from ..storage.models import RENEWED
from . import registry


class Plan(models.Model):
    """One plan of a product (registry.py): what it allows, for a price a
    month, a price a year, or both. All but its product and its code is the
    operator's to change (services.save_plan): who bought it has a
    PlanPurchase and an order of their own, which a change does not touch."""

    product = models.CharField(max_length=20)
    code = models.SlugField(max_length=40, help_text="Its name in addresses and for programs, such as pro. Fixed from the first day.")
    name = models.CharField(max_length=60, help_text="As the page and the invoice say it, in full: UltraAI Cloud Pro.")
    summary = models.CharField(max_length=200, blank=True, help_text="What a buyer reads under the name.")
    monthly = models.DecimalField("price a month", max_digits=9, decimal_places=2, null=True, blank=True)
    yearly = models.DecimalField("price a year", max_digits=9, decimal_places=2, null=True, blank=True)
    grants = models.JSONField("what it allows", default=dict)
    rank = models.PositiveSmallIntegerField("place", default=0, help_text="The smaller number stands first.")
    active = models.BooleanField("offered", default=False, help_text="Switched off it is not sold any more; who has it keeps it.")
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["product", "rank", "pk"]
        constraints = [models.UniqueConstraint(fields=["product", "code"], name="plan_code_once")]

    def __str__(self) -> str:
        return self.name

    @property
    def of(self) -> registry.Product:
        return registry.PRODUCTS[self.product]

    @property
    def lines(self) -> list[str]:
        """What it allows, as a buyer reads it."""
        return registry.lines(self.product, self.grants)

    def price(self, pricing: str) -> Decimal | None:
        """The price of a listing's pricing model, "monthly" or "yearly"."""
        return {"monthly": self.monthly, "yearly": self.yearly}.get(pricing)


class PlanPurchase(models.Model):
    """What an order bought, as the plan was then: a subscription keeps its
    name, its price (the order's) and what it allows, whatever becomes of
    the plan."""

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="plan")
    plan = models.ForeignKey(Plan, on_delete=models.PROTECT, related_name="purchases")
    product = models.CharField(max_length=20, db_index=True)
    name = models.CharField(max_length=60)
    grants = models.JSONField("what it allows", default=dict)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.name} ({self.order.status})"

    @property
    def lasts(self) -> bool:
        """Whether the account has it today."""
        return self.order.valid_until is not None and self.order.valid_until >= timezone.localdate()

    @property
    def renews(self) -> bool:
        return self.order.subscription_status in RENEWED

    @property
    def lines(self) -> list[str]:
        return registry.lines(self.product, self.grants)
