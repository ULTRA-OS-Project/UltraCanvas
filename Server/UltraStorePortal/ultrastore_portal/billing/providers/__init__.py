"""The payment providers: which there are, and which one sells.

- **Which one sells is a setting** (PAYMENT_PROVIDER): another one takes over
  with the settings changed and the portal restarted.
- **An order keeps the provider it was paid through** (Order.provider): its
  renewals, its refund and the end of its subscription are that one's, also
  when the store sells through another by then. So a provider's own settings
  stay as long as a subscription made with it runs.

One more provider is one more module with its class in PROVIDERS, its
settings in settings.py and, for its reports, an address in api/billing.py.

Version: 0.1.0
"""

from __future__ import annotations

from django.conf import settings

from .base import BadSignature, HandOff, NotConfigured, Provider, ProviderError, Purchase, Report
from .dummy import TestProvider
from .skrill import SkrillProvider
from .stripe import StripeProvider

__all__ = ["BadSignature", "HandOff", "NotConfigured", "PROVIDERS", "Provider", "ProviderError", "Purchase", "Report", "current", "get"]

PROVIDERS: dict[str, Provider] = {provider.key: provider for provider in (StripeProvider(), SkrillProvider(), TestProvider())}


def get(key: str) -> Provider | None:
    return PROVIDERS.get(key)


def current() -> Provider | None:
    """The one the store sells through; None when it sells nothing."""
    return get(settings.PAYMENT_PROVIDER)
