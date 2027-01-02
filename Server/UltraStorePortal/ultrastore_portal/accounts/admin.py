from django import forms
from django.contrib import admin
from django.contrib.auth.admin import UserAdmin as DjangoUserAdmin

from .models import OperatorSession, StaffInvitation, TwoFactor, User
from .roles import ABOUT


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
    list_display = ["email", "name", "email_verified", "is_staff", "role", "is_active", "state", "erase_after", "date_joined"]
    list_filter = ["is_staff", "is_active", "email_verified"]
    search_fields = ["email", "name"]
    fieldsets = [
        (None, {"fields": ["email", "password"]}),
        ("Person", {"fields": ["name", "email_verified"]}),
        ("Permissions", {"fields": ["is_active", "is_staff", "operator_roles", "operator_name", "second_factor_due", "is_superuser", "groups", "user_permissions"]}),
        ("Dates", {"fields": ["last_login", "date_joined"]}),
        ("Leaving", {"fields": ["closed_at", "deletion_requested_at", "erase_after", "erased_at"]}),
    ]
    # Leaving is the person's own doing (accounts/closure.py) or the daily
    # maintenance's: the admin site shows it and does not set it.
    readonly_fields = ["closed_at", "deletion_requested_at", "erase_after", "erased_at"]
    add_fieldsets = [(None, {"classes": ["wide"], "fields": ["email", "name", "password1", "password2", "email_verified", "is_staff", "operator_roles"]})]
    inlines = [TwoFactorInline]

    def formfield_for_dbfield(self, db_field, request, **kwargs):
        """The roles as boxes to tick (the Staff page is where they are set
        day by day; here is the way in when nobody there can)."""
        if db_field.name == "operator_roles":
            return forms.MultipleChoiceField(label="Operator's roles", required=False, widget=forms.CheckboxSelectMultiple,
                                             choices=[(role, f"{role}: {about}") for role, about in ABOUT.items()],
                                             help_text="An operator without a role opens nothing.")
        return super().formfield_for_dbfield(db_field, request, **kwargs)


@admin.register(StaffInvitation)
class StaffInvitationAdmin(admin.ModelAdmin):
    list_display = ["email", "roles", "invited_by", "created", "accepted", "withdrawn"]
    search_fields = ["email"]

    def has_add_permission(self, request) -> bool:
        return False

    def has_change_permission(self, request, obj=None) -> bool:
        return False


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
