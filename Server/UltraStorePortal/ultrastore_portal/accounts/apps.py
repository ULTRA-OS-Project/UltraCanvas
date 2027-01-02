from django.apps import AppConfig
from django.contrib.admin import apps as admin_apps


class AccountsConfig(AppConfig):
    name = "ultrastore_portal.accounts"
    label = "accounts"
    verbose_name = "Accounts"


class PortalAdminConfig(admin_apps.AdminConfig):
    """Django's admin site, opened as the operator's pages are (site.py)."""

    default = False   # named in INSTALLED_APPS itself; this package's own is the one above
    default_site = "ultrastore_portal.accounts.site.PortalAdminSite"
