"""The reviews in the admin site (/admin/), as they are: read only. One is
taken off the page, with the reason its writer reads, on the operator's page
(/operator/reviews/<n>/), and nobody writes a rating by hand.

Version: 0.1.0
"""

from django.contrib import admin

from ..store.admin import ReadOnlyAdmin
from .models import AppReview


@admin.register(AppReview)
class AppReviewAdmin(ReadOnlyAdmin):
    list_display = ["app", "rating", "title", "name", "bought", "helpful", "removed_at", "created"]
    list_filter = ["rating", "bought"]
    search_fields = ["app__name", "app__app_id", "title", "text", "name"]
