"""What every page knows: the store's categories and the signed-in person's
publisher, and what an operator's role may change."""

from functools import lru_cache

from django.conf import settings
from django.utils.functional import SimpleLazyObject

from .. import waiting
from ..accounts import factor_removal, operators
from ..identity import hosts
from ..shops import constants as shops_constants
from ..shops import services as shops_services
from ..store import constants, services
from ..verify import services as verify


def portal(request):
    verify_site = hosts.on_verify_host(request)
    account_site = hosts.split() and hosts.on_account_host(request)
    return {
        "store_categories": constants.CATEGORIES,
        "store_download_url": settings.STORE_DOWNLOAD_URL,
        "base_url": settings.BASE_URL,
        # The account's own host has its own top and bottom of the page
        # (templates/base.html), with nothing of the store in them.
        "account_site": account_site,
        # UltraVerify's own host has one as well (verify/).
        "verify_site": verify_site, "verify_on": settings.VERIFY,
        # Whose page it is: the account's own name on its host, the store's here.
        "brand": hosts.brand() if account_site else "UltraVerify" if verify_site else "UltraStore",
        "store_root": hosts.store_root(),
        "promote_on": settings.PROMOTE,
        "affiliates_on": settings.AFFILIATES,
        "my_publisher": SimpleLazyObject(lambda: services.publisher_of(request.user)),
        "my_role": SimpleLazyObject(lambda: getattr(services.membership_of(request.user), "role", "")),
        # What the operator looking at a page may read and change, by the
        # permission's name with an underscore for the dot (`may.orders_read`,
        # `may.review_decide`): the menu and a page show nothing else
        # (accounts/roles.py).
        "may": SimpleLazyObject(lambda: {name.replace(".", "_"): True for name in getattr(request.user, "permissions", ())}),
        # The day by which an operator has to turn two-factor sign-in on, and where (operator/base.html).
        "factor_due": SimpleLazyObject(lambda: operators.factor_due(request.user) if request.user.is_authenticated else None),
        "factor_address": operators.factor_address,
        # A second factor the team is about to take off, and the page that stops it (accounts/factor_removal.py): on every page of whoever is signed in.
        "factor_going": SimpleLazyObject(lambda: factor_removal.pending(request.user) if request.user.is_authenticated else None),
        "factor_stop_url": lambda: factor_removal.link(factor_removal.pending(request.user)),
        # What the operator has still to look at (operator/base.html). Asked for once, and only by a page that shows it.
        "ads_waiting": lru_cache(waiting.ads_count), "products_waiting": lru_cache(waiting.products_count),
        "checks_waiting": lru_cache(verify.waiting_count), "questions_waiting": lru_cache(waiting.questions_count),
        "shops": shops_constants.SHOPS,
        "basket_count": SimpleLazyObject(lambda: shops_services.basket_count(request)),
    }
