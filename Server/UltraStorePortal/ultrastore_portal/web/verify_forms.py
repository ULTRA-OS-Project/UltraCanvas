"""UltraVerify's forms (web/verify.py, web/operator_verify.py).

What they do not ask for is on purpose: an applicant is not asked for the
address a letter goes to (it is the record's), and an operator has no field
for the number of anybody's document.

Version: 0.2.0 - the picture, the phone number; the name in two parts
Version: 0.1.0
"""

from __future__ import annotations

import re

from django import forms
from django.core.exceptions import ValidationError
from django.utils import timezone

from ..billing.tax import EU
from ..verify import services
from ..verify.constants import DOCUMENTS, EVIDENCE_MB, KIND_CHOICES, KINDS
from ..verify.methods import domain as domains
from ..verify.methods import vies
from ..verify.models import Representative
from .forms import DependentFieldsMixin

OTHER_COUNTRY = "other"


class DateInput(forms.DateInput):
    input_type = "date"

    def __init__(self, **kwargs):
        super().__init__(format="%Y-%m-%d", **kwargs)


class CountryMixin:
    """The EU's countries by name, and any other by its two letters."""

    def clean_country(self) -> str:
        value = (self.cleaned_data["country"] or "").strip().upper()
        if not re.fullmatch(r"[A-Z]{2}", value):
            raise ValidationError("A country is its two letters: DE, FR, CH.")
        return "GR" if value == "EL" else value


def _countries():
    return forms.CharField(max_length=2, initial="DE", help_text="Its two letters: DE, AT, FR, CH.",
                           widget=forms.TextInput(attrs={"list": "countries", "autocapitalize": "characters", "class": "text-uppercase"}))


COUNTRY_LIST = sorted(EU.items(), key=lambda row: row[1])


class OrganisationForm(DependentFieldsMixin, CountryMixin, forms.Form):
    kind = forms.ChoiceField(label="What is it?", choices=KIND_CHOICES)
    name = forms.CharField(label="Name", max_length=200, help_text="As it is in its register, with its legal form.")
    country = _countries()
    register = forms.CharField(label="Register", max_length=200, required=False,
                               help_text="Where we find it: the court and its register (Amtsgericht Bochum, HRB), the school directory, the authority that gave the trade licence.")
    number = forms.CharField(label="Number in the register", max_length=80, required=False)
    vat_id = forms.CharField(label="VAT id", max_length=20, required=False, help_text="If it has one, with its country: DE123456789.")
    domain = forms.CharField(label="Website", max_length=253, required=False,
                             help_text="If it has one: example.org. You can prove later that it is yours; it is then on the public page.")
    position = forms.CharField(label="What are you there?", max_length=120, required=False, help_text="Managing director, head teacher, board member, IT.")
    how = forms.ChoiceField(label="What shows that you may act for it?", required=False, choices=[
        (Representative.REGISTER, "I am named in the register"), (Representative.AUTHORITY, "A written authority, which I send")])

    depends = [("how", "kind", [key for key, kind in KINDS.items() if not kind.is_person], ""),
               ("position", "kind", [key for key, kind in KINDS.items() if not kind.is_person], "")]

    def clean_vat_id(self) -> str:
        value = self.cleaned_data["vat_id"].strip()
        if value and not vies.clean(value):
            raise ValidationError("That is no VAT id of the EU: DE123456789. A German tax number is something else; leave this empty then.")
        return vies.clean(value)

    def clean_domain(self) -> str:
        return clean_domain(self.cleaned_data["domain"])


def clean_domain(value: str) -> str:
    if value.strip() and not domains.clean(value):
        raise ValidationError("That is no domain: example.org")
    return domains.clean(value)


class CodeForm(forms.Form):
    code = forms.CharField(label="The code from the letter", max_length=40, widget=forms.TextInput(attrs={
        "autocomplete": "off", "autocapitalize": "characters", "spellcheck": "false", "placeholder": "ABCD-EFG-HJK"}))


class CallForm(forms.Form):
    wish = forms.CharField(label="When does it suit you?", max_length=500, widget=forms.Textarea(attrs={"rows": 3}),
                           help_text="A few days and times, with your time zone. The call takes ten minutes.")


class PaperForm(forms.Form):
    file = forms.FileField(label="The paper", widget=forms.ClearableFileInput(attrs={"accept": ".pdf,.png,.jpg,.jpeg"}),
                           help_text="A PDF, PNG or JPEG, up to 10 MB. Never send a copy of an identity document: we look at that in the call.")


class PictureForm(forms.Form):
    file = forms.FileField(label="The picture", widget=forms.ClearableFileInput(attrs={"accept": ".png,.jpg,.jpeg", "data-picture": ""}),
                           help_text=f"A JPEG or PNG, up to {EVIDENCE_MB} MB, of the side with your picture, name and birthday.")


class PhoneForm(forms.Form):
    number = forms.CharField(label="Your phone number", max_length=40, widget=forms.TextInput(attrs={"autocomplete": "tel", "inputmode": "tel", "placeholder": "+49 170 1234567"}),
                             help_text="With the country's code. We text a code to it, and do not keep the number.")


class PhoneCodeForm(forms.Form):
    code = forms.CharField(label="The code from the text", max_length=16, widget=forms.TextInput(attrs={"autocomplete": "one-time-code", "inputmode": "numeric", "placeholder": "123456"}))


class TextForm(forms.Form):
    text = forms.CharField(label="Your answer", max_length=4000, widget=forms.Textarea(attrs={"rows": 4}))


class DomainForm(forms.Form):
    domain = forms.CharField(label="Domain", max_length=253, required=False)

    def clean_domain(self) -> str:
        return clean_domain(self.cleaned_data["domain"])


class InviteForm(forms.Form):
    email = forms.EmailField(label="Email address", help_text="They sign in with an ULTRA OS account, and their identity is checked in a video call.")


class EndForm(forms.Form):
    account = forms.IntegerField(min_value=1, widget=forms.HiddenInput)


class UninviteForm(forms.Form):
    invitation = forms.IntegerField(min_value=1, widget=forms.HiddenInput)


# -- the operator's ----------------------------------------------------------

class RecordForm(forms.Form):
    register = forms.CharField(max_length=200, help_text="Amtsgericht Bochum; Schulverzeichnis NRW; VIES.")
    number = forms.CharField(max_length=80, required=False, help_text="HRB 12345; the school's number.")
    name = forms.CharField(max_length=200, help_text="Exactly as the entry has it.")
    address = forms.CharField(max_length=500, widget=forms.Textarea(attrs={"rows": 4}),
                              help_text="As the entry has it, line by line, with the country. The letter goes here and nowhere else: never take it from the applicant.")
    link = forms.URLField(max_length=500, required=False, assume_scheme="https")
    said = forms.CharField(label="What the entry says", max_length=4000, required=False, widget=forms.Textarea(attrs={"rows": 4}),
                           help_text="What the decision rests on: who may act for it, since when. Sealed.")


class SetCallForm(forms.Form):
    at = forms.DateTimeField(label="When (UTC)", widget=forms.DateTimeInput(attrs={"type": "datetime-local"}, format="%Y-%m-%dT%H:%M"))
    link = forms.URLField(label="The call's address", max_length=500, assume_scheme="https", help_text="A room for this call alone. Do not record it.")


class PersonForm(CountryMixin, forms.Form):
    """There is no field for the document's number, and none is to be written anywhere."""

    first = forms.CharField(label="First names", max_length=120, required=False, help_text="All of them, as the document has them. Sealed.")
    surname = forms.CharField(label="Surname", max_length=120, help_text="A single name, without another one, goes here. Sealed.")
    birthday = forms.DateField(widget=DateInput(), help_text="Sealed.")
    document = forms.ChoiceField(choices=DOCUMENTS)
    country = forms.CharField(label="Its country", max_length=2, help_text="The two letters of the country that issued it.",
                              widget=forms.TextInput(attrs={"list": "countries", "class": "text-uppercase"}))
    expires = forms.DateField(label="Valid until", widget=DateInput())
    before = forms.ChoiceField(label="Compared with the check before", required=False, choices=[
        ("", "The same name, birthday and country"), (services.SAME, "The same person, with another name or a document of another country"),
        (services.OTHER, "Another person: this account acts for nobody any more")],
        help_text="This account was checked before. Open that check's name above when you are not sure.")
    seen = forms.BooleanField(label="I saw the person and the document together, and they match.")

    def __init__(self, *args, again: bool = False, picture: bool = False, **kwargs):
        super().__init__(*args, **kwargs)
        if picture:
            self.fields["seen"].label = "I can read all of this on the picture, and nothing on it looks altered."
        if not again:
            del self.fields["before"]

    def clean_expires(self):
        value = self.cleaned_data["expires"]
        if value < timezone.localdate():
            raise ValidationError("The document is no longer valid.")
        return value


class ActingForm(forms.Form):
    basis = forms.ChoiceField(label="What shows it?")
    note = forms.CharField(label="What you saw", max_length=1000, widget=forms.Textarea(attrs={"rows": 3}),
                           help_text="The line of the entry, or the authority's date and who signed it. Sealed. The paper itself is deleted now.")

    def __init__(self, *args, organisation, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["basis"].choices = [(key, name) for key, name in Representative.BASES if key in Representative.CHECKED
                                        and (key == Representative.SELF) == organisation.kind_of.is_person]


class NoteForm(forms.Form):
    text = forms.CharField(label="Text", max_length=4000, widget=forms.Textarea(attrs={"rows": 3}))
