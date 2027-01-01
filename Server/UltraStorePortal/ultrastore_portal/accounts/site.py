"""The admin site: for emergencies and for the records behind the pages. It
asks for what the operator's pages ask for - an operator's account with the
second factor on, once its time is over - and what one opens there is
Django's own permissions, a superuser's all of it.
"""

from __future__ import annotations

from django.contrib.admin import AdminSite

from . import operators


class PortalAdminSite(AdminSite):
    def has_permission(self, request) -> bool:
        return super().has_permission(request) and not operators.factor_missing(request.user)
