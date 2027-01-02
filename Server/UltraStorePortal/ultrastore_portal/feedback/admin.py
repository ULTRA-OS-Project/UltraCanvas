"""The feedback board in the admin site (/admin/): its records as they are.
The team works in UltraAdminSupport, through the JSON service, which
writes every change of status into the item's thread; here an item and its
thread are read-only, and the product list and the standard replies can be
edited as in the application.
"""

from django.contrib import admin

from ..store.admin import ReadOnlyAdmin
from .models import Attachment, Entry, Help, Item, Product, Reply


@admin.register(Product)
class ProductAdmin(admin.ModelAdmin):
    list_display = ["product_id", "name", "kind", "internal", "retired", "assignee"]
    list_filter = ["kind", "internal", "retired"]
    search_fields = ["product_id", "name"]


@admin.register(Reply)
class ReplyAdmin(admin.ModelAdmin):
    list_display = ["reply_id", "title", "status", "shown", "position"]
    search_fields = ["reply_id", "title", "body"]


class EntryInline(admin.TabularInline):
    model = Entry
    extra = 0
    can_delete = False
    fields = ["kind", "author_name", "staff", "body", "created_at"]
    readonly_fields = fields

    def has_add_permission(self, request, obj=None):
        return False


class AttachmentInline(admin.TabularInline):
    model = Attachment
    extra = 0
    can_delete = False
    fields = ["name", "media_type", "size", "created_at"]
    readonly_fields = fields

    def has_add_permission(self, request, obj=None):
        return False


class HelpInline(admin.TabularInline):
    """What a question to the team carries beside the item - and not the
    secret, which is the person's key to it."""

    model = Help
    fk_name = "item"
    extra = 0
    can_delete = False
    fields = ["channel", "mailbox", "about_kind", "about_ref", "confirmed_at", "waiting_since", "solved_at", "emptied_at"]
    readonly_fields = fields

    def has_add_permission(self, request, obj=None):
        return False


@admin.register(Item)
class ItemAdmin(ReadOnlyAdmin):
    list_display = ["id", "kind", "title", "product", "status", "private", "votes", "assignee", "created_at"]
    list_filter = ["kind", "status", "private"]
    search_fields = ["title", "body", "product", "author_name"]
    inlines = [HelpInline, EntryInline, AttachmentInline]
