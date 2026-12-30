"""The storage offers in the admin site (/admin/), as they are. They are
set on the operator's page (/operator/storage/), which keeps the audit log.

Version: 0.2.0 - the first and the last day
Version: 0.1.0
"""

from django.contrib import admin

from .models import StoragePlan, StoragePurchase


@admin.register(StoragePlan)
class StoragePlanAdmin(admin.ModelAdmin):
    list_display = ["gigabytes", "title", "monthly", "yearly", "active", "starts", "ends"]
    list_filter = ["active"]


@admin.register(StoragePurchase)
class StoragePurchaseAdmin(admin.ModelAdmin):
    list_display = ["order", "gigabytes", "title"]
    raw_id_fields = ["order", "plan"]
