"""What an affiliate fills in - the application and the details that can be
changed later - checked in one place for the page in the browser
(web/affiliates.py) and for the UltraAffiliates application
(api/affiliates.py).

Version: 0.27.0
"""

from __future__ import annotations

from django import forms
from django.core.exceptions import ValidationError

from . import services
from .models import AffiliateProfile

TERMS = ("I accept the affiliate terms: I say that it is advertising wherever I put a link, I do not bid on a merchant's name in search "
         "advertising, and I am eighteen or older")


class PaidByForm(forms.ModelForm):
    """Where a commission is paid: a Skrill address only while the store has
    a Skrill account to pay it from, or the profile names one."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        if not services.skrill_api().configured and not self.instance.skrill_email:
            del self.fields["skrill_email"]


class ApplyForm(PaidByForm):
    accept_terms = forms.BooleanField(label=TERMS, required=True)

    class Meta:
        model = AffiliateProfile
        fields = ["handle", "phone", "website", "channels", "legal_name", "vat_id", "payout_details", "skrill_email"]
        widgets = {"channels": forms.Textarea(attrs={"rows": 3}), "payout_details": forms.Textarea(attrs={"rows": 3})}

    def clean_handle(self):
        handle = self.cleaned_data["handle"].strip()
        if AffiliateProfile.objects.filter(handle__iexact=handle).exists() or handle.lower().startswith("erased."):
            raise ValidationError("That name is taken.", code="taken")
        return handle

    def clean_phone(self):
        phone = "".join(self.cleaned_data["phone"].split())
        digits = phone[1:] if phone.startswith("+") else phone
        if not phone.startswith("+") or not digits.isdigit() or not 7 <= len(digits) <= 15:
            raise ValidationError("With the country's code, digits only: +491701234567.", code="phone")
        return phone

    def profile_fields(self) -> dict:
        """What services.apply() is given of it."""
        return {name: self.cleaned_data[name] for name in self.fields if name in self.Meta.fields}


class ProfileEditForm(PaidByForm):
    class Meta:
        model = AffiliateProfile
        fields = ["website", "channels", "legal_name", "vat_id", "payout_details", "skrill_email"]
        widgets = {"channels": forms.Textarea(attrs={"rows": 3}), "payout_details": forms.Textarea(attrs={"rows": 3})}

    def save(self, commit: bool = True) -> AffiliateProfile:
        """The page and the application both save here, so neither can change
        where the money goes without the person being told."""
        profile = super().save(commit=False)
        return services.save_details(profile, list(self.fields)) if commit else profile
