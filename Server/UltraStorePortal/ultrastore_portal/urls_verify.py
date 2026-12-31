"""The addresses of UltraVerify's own host (ULTRASTORE_PORTAL_VERIFY_URL,
https://verify.ultraos.eu): its pages at the root, its JSON service under
/v1/, the sign-in through the account, and nothing of the store. A request to
that host is answered from here (identity/hosts.py, AccountHostMiddleware).
Without a host of its own the same pages are under <root>/verify/ (urls.py).

Version: 0.1.0
"""

from django.urls import include, path

from .api import views as api
from .identity import sso
from .urls import account_patterns
from .verify.urls import verify_api_patterns, verify_patterns

urlpatterns = [
    path("", include(verify_patterns)),
    path("v1/", include(verify_api_patterns)),
    # Signing in and out goes through the account; the rest of its addresses lead there.
    path("account/", include(account_patterns)),
    path("sso/callback", sso.callback, name="sso_callback"),
    path("healthz", api.healthz, name="healthz"),
]
