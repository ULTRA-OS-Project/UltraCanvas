"""Where UltraVerify's tables are: the portal's database, or - with
ULTRASTORE_PORTAL_VERIFY_DB set - one of their own. No table here has a
foreign key into another module's, so either works; what this module does
together with the portal's (the audit log, the queue of mails) runs in a
transaction of each.

Version: 0.1.0
"""

from __future__ import annotations

from contextlib import contextmanager

from django.conf import settings
from django.db import DEFAULT_DB_ALIAS, transaction

APP, OWN = "verify", "verify"


def alias() -> str:
    return OWN if OWN in settings.DATABASES else DEFAULT_DB_ALIAS


class Router:
    """Named in DATABASE_ROUTERS when the tables have a database of their own."""

    def db_for_read(self, model, **hints):
        return OWN if model._meta.app_label == APP else None

    db_for_write = db_for_read

    def allow_relation(self, first, second, **hints):
        ours = (first._meta.app_label == APP, second._meta.app_label == APP)
        return True if all(ours) else False if any(ours) else None   # None: not ours to say

    def allow_migrate(self, db, app_label, **hints):
        return (db == OWN) == (app_label == APP)


@contextmanager
def atomic():
    """Both databases or neither, as far as two can: the portal's is
    committed last, and with it goes what waits for the commit (the mails)."""
    with transaction.atomic(), transaction.atomic(using=alias()):
        yield
