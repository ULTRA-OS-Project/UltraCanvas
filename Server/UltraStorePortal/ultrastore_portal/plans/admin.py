"""The plans in the admin site (/admin/), as they are. They are set on the
operator's page (/operator/plans/), which checks what a plan allows and keeps
the audit log.
"""

from django.contrib import admin

from .models import Plan, PlanPurchase


@admin.register(Plan)
class PlanAdmin(admin.ModelAdmin):
    list_display = ["name", "product", "code", "monthly", "yearly", "active"]
    list_filter = ["product", "active"]


@admin.register(PlanPurchase)
class PlanPurchaseAdmin(admin.ModelAdmin):
    list_display = ["order", "product", "name"]
    list_filter = ["product"]
    raw_id_fields = ["order", "plan"]
