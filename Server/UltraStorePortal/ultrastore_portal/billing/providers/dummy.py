"""The test provider: a page with a button where the payment provider's page
is, on a developer's machine and in the tests. No money moves; what the
button says comes to the store as a report like any other.

Version: 0.1.0
"""

from __future__ import annotations

import secrets
from decimal import Decimal

from .base import HandOff, Provider, Purchase, Report


class TestProvider(Provider):
    __test__ = False   # a provider, not a test case

    key = "test"
    name = "the test provider"
    takes = "No money moves."

    @property
    def sandbox(self) -> bool:
        return True

    def hand_off(self, purchase: Purchase) -> HandOff:
        """Nowhere: the portal shows the page with the button itself."""
        return HandOff("")

    def refund(self, payment: str, *, amount: Decimal, currency: str, whole: bool, reference: str, note: str = "", once: str = "") -> str:
        return ""

    def end_recurring(self, recurring: str) -> None:
        return None


def report(kind: str, reference: str, amount: Decimal, currency: str, *, payment: str = "", recurring: str = "", payer_email: str = "") -> Report:
    """What the button says happened."""
    return Report(kind, TestProvider.key, reference=reference, payment=payment or "T" + secrets.token_hex(6), amount=amount, currency=currency,
                  recurring=recurring, payer_email=payer_email or "buyer@example.org")
