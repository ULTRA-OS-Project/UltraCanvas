"""ULTRA OS News in the admin site (/admin/): the posts as they are. They
are written and published on the operator's pages (/operator/news/), which
keep the audit log; here a post can be corrected as a record.

Version: 0.1.0
"""

from django.contrib import admin

from .models import Post


@admin.register(Post)
class PostAdmin(admin.ModelAdmin):
    list_display = ["title", "category", "pinned", "published_at", "expires_at", "author_name"]
    list_filter = ["category", "pinned"]
    search_fields = ["title", "summary", "body", "slug"]
    readonly_fields = ["author", "author_name", "created", "updated"]
