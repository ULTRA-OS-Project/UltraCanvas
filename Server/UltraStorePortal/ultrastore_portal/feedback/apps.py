from django.apps import AppConfig
from django.db.models.signals import post_migrate


def _seed(sender, using="default", **kwargs) -> None:
    """After every migrate - the service runs one at each start
    (deploy/ultrastore-portal.service) - the product list and the standard
    replies follow the code (services.seed)."""
    from django.db import connections

    from . import services
    from .models import Product

    if Product._meta.db_table in connections[using].introspection.table_names():   # not when the app was migrated away
        services.seed()


class FeedbackConfig(AppConfig):
    name = "ultrastore_portal.feedback"
    label = "feedback"
    verbose_name = "Feedback (UltraFeedback)"

    def ready(self) -> None:
        post_migrate.connect(_seed, sender=self)
