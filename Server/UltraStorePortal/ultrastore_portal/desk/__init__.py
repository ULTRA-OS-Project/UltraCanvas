"""The desk: everything the team decides beside people's questions, as the
application UltraAdminSupport shows it (api/desk.py has the calls).

    sheets.py      what a page is made of, and how a thing is offered and done
    store.py       publishers, releases, the shops' products, apps
    programmes.py  affiliates, merchants' reports, ads, campaigns, places, policy, settings
    money.py       payouts and tax
    checks.py      UltraVerify's cases and the confirmed organisations
    audit.py       the audit log

The operator's pages in the browser stay: both call the same functions, so a
rule is written once. A new kind is a class with @kind in one of these files
(or a new one, imported below); the application shows it without being
changed, but for the translations of its words
(Apps/UltraAdminSupport/ui/DeskTexts.cpp).
"""

from ..affiliates.services import AffiliateError
from ..billing.payouts import PayoutError
from ..promote.services import Refused as PromoteRefused
from ..shops.services import ShopError
from ..store.services import Refused as StoreRefused
from ..verify.services import Refused as VerifyRefused
from . import store, programmes, money, checks, audit   # noqa: F401  (each puts its kinds on the desk, in this order)
from .sheets import KINDS

REFUSALS = (StoreRefused, ShopError, AffiliateError, PayoutError, PromoteRefused, VerifyRefused)

__all__ = ["KINDS", "REFUSALS"]
