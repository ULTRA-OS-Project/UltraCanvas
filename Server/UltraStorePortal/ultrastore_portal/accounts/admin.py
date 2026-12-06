from django.contrib import admin
from django.contrib.auth.admin import UserAdmin as DjangoUserAdmin

from .models import OperatorSession, TwoFactor, User


class TwoFactorInline(admin.StackedInline):
    """The account's second factor, to see and to remove: somebody who lost
    the phone and the recovery codes is let in again by removing it, after
    an operator checked who is asking another way. The secret is not shown."""

    model = TwoFactor
    fields = ["enabled_at", "created", "codes_left"]
    readonly_fields = fields
    extra = 0
    max_num = 0
    verbose_name_plural = "second factor"

    @admin.display(description="recovery codes left")
    def codes_left(self, record) -> int:
        return len(record.recovery or [])


@admin.register(User)
class UserAdmin(DjangoUserAdmin):
    ordering = ["email"]
    list_display = ["email", "name", "email_verified", "is_staff", "operator_role", "is_active", "state", "erase_after", "date_joined"]
    list_filter = ["is_staff", "operator_role", "is_active", "email_verified"]
    search_fields = ["email", "name"]
    fieldsets = [
        (None, {"fields": ["email", "password"]}),
        ("Person", {"fields": ["name", "email_verified"]}),
        ("Permissions", {"fields": ["is_active", "is_staff", "operator_role", "is_superuser", "groups", "user_permissions"]}),
        ("Dates", {"fields": ["last_login", "date_joined"]}),
        ("Leaving", {"fields": ["closed_at", "deletion_requested_at", "erase_after", "erased_at"]}),
    ]
    # Leaving is the person's own doing (accounts/closure.py) or the daily
    # maintenance's: the admin site shows it and does not set it.
    readonly_fields = ["closed_at", "deletion_requested_at", "erase_after", "erased_at"]
    add_fieldsets = [(None, {"classes": ["wide"], "fields": ["email", "name", "password1", "password2", "email_verified", "is_staff", "operator_role"]})]
    inlines = [TwoFactorInline]


@admin.register(OperatorSession)
class OperatorSessionAdmin(admin.ModelAdmin):
    """The sign-ins of the team's applications: read, and ended by deleting."""

    list_display = ["user", "created", "expires", "ended"]
    list_filter = ["ended"]
    search_fields = ["user__email"]
    readonly_fields = ["user", "created", "expires", "ended"]
    exclude = ["token_hash"]

    def has_add_permission(self, request) -> bool:
        return False
