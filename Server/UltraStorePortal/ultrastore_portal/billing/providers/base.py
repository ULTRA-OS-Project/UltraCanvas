"""What the store asks of a payment provider and what one tells the store -
the same whichever provider it is.

A provider is one class behind `Provider`. The store asks four things:

- `hand_off`: where to send a buyer who wants to pay a `Purchase`;
- `refund`: money given back, whole or in part;
- `end_recurring`: the buyer of a subscription is charged no more;
- `problems`: what is wrong with the set-up at the provider's side.

And a provider tells the store what happened with a `Report`, made from its
own signed message once the signature is right: nothing outside a
provider's module knows whose fields, signatures or status words they were.
What a report does to an order is services.py's.

Version: 0.1.0
"""

from __future__ import annotations

from dataclasses import dataclass
from decimal import Decimal

from django.conf import settings


class ProviderError(Exception):
    """The provider refused, or did not answer: the sentence for the
    person who asked."""


class NotConfigured(ProviderError):
    """The store's settings do not let it ask this of the provider."""


class BadSignature(Exception):
    """A message that is not the provider's."""


@dataclass(frozen=True)
class Purchase:
    """What a buyer is sent to pay: an order, a basket of several orders or
    a publisher's advertising balance."""

    reference: str                     # the store's own id of it; the provider's reports carry it back
    amount: Decimal                    # what is charged now
    currency: str
    name: str                          # what the payment page calls it
    detail: str                        # the app's id, or how many orders
    return_url: str
    cancel_url: str
    language: str = ""
    email: str = ""
    cycle: str = ""                    # a subscription: "month" or "year"
    renewal: Decimal | None = None     # and what each later period costs
    tried: str = ""                    # the payment of an earlier try that failed


@dataclass(frozen=True)
class HandOff:
    """Where the buyer goes: an address the browser is sent to, or - with
    `fields` - a form it posts there."""

    url: str
    fields: dict[str, str] | None = None


@dataclass(frozen=True)
class Report:
    """What a provider said happened to a payment."""

    # The first payment of an order, a basket or a top-up.
    PAID, PENDING, CANCELLED, FAILED = "paid", "pending", "cancelled", "failed"
    # A subscription's later ones, and its end at the provider.
    RENEWED, RENEWAL_FAILED, ENDED = "renewed", "renewal_failed", "ended"
    # Money that goes back: the buyer's bank asks, the buyer's bank has it,
    # the store's operator gave it back on the provider's own pages, and
    # money given back that did not arrive.
    DISPUTED, CHARGEBACK, REFUNDED, REFUND_FAILED = "disputed", "chargeback", "refunded", "refund_failed"

    kind: str
    provider: str                      # the provider's key
    reference: str = ""                # Purchase.reference; empty when the provider names the payment alone
    payment: str = ""                  # the provider's id of the payment the report is about
    amount: Decimal | None = None
    currency: str = ""
    recurring: str = ""                # the provider's id of the subscription's recurring payment
    payer_email: str = ""
    refund: str = ""                   # REFUNDED, REFUND_FAILED: the provider's id of the refund
    reason: str = ""                   # the provider's word for why

    @property
    def money(self) -> str:
        return f"{'?' if self.amount is None else format(self.amount, '.2f')} {self.currency}".strip()

    @property
    def because(self) -> str:
        return f" ({self.reason})" if self.reason else ""


class Provider:
    """One payment provider. The settings are read when they are needed, so
    a provider object holds nothing."""

    key = ""                           # PAYMENT_PROVIDER, and Order.provider
    name = ""                          # as a person reads it
    takes = ""                         # what the buyer can pay with, a sentence of the hand-off page
    needs: tuple[str, ...] = ()        # the settings without which it takes no money

    def missing(self) -> list[str]:
        """The settings it lacks to take money, by their full names."""
        return ["ULTRASTORE_PORTAL_" + name for name in self.needs if not getattr(settings, name)]

    @property
    def configured(self) -> bool:
        return not self.missing()

    @property
    def sandbox(self) -> bool:
        """Whether what it takes is no real money."""
        return False

    def hand_off(self, purchase: Purchase) -> HandOff:
        raise NotImplementedError

    def refund(self, payment: str, *, amount: Decimal, currency: str, whole: bool, reference: str, note: str = "", once: str = "") -> str:
        """`amount` of this payment given back; `whole` when that is all of
        it. `once` names this refund, so that asking twice gives the money
        back once where the provider can tell. The refund's id."""
        raise NotImplementedError

    def end_recurring(self, recurring: str) -> None:
        """The recurring payment is charged no more. One that has ended
        already is no error."""
        raise NotImplementedError

    def problems(self) -> list[str]:
        """What keeps it from working that the settings alone do not show,
        asked of the provider itself (`ultrastore-portal money provider`)."""
        return []

