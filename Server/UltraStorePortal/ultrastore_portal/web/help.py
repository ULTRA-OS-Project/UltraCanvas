"""The help page, /help/: a question to the team from a browser, and the
conversation it becomes (feedback/conversations.py).

Signed in, somebody writes at once and picks what it is about. Somebody who
cannot sign in gives an email address and gets a link; whoever opens it
reads that address, and writes there. The page says the same whether or not
there is an account with the address, and takes the limits of the account's
doors (accounts/shield.py). Opening the mailed link changes nothing - a mail
server that looks at links first opens it as well.
"""

from __future__ import annotations

from django import forms
from django.conf import settings
from django.contrib import messages
from django.core.mail import send_mail
from django.http import Http404
from django.shortcuts import redirect, render
from django.template.loader import render_to_string
from django.urls import reverse
from django.utils.translation import get_language_from_request
from django.views.decorators.cache import never_cache

from ..accounts import shield
from ..feedback import conversations, services
from ..feedback.constants import SUPPORT
from ..feedback.models import Entry, Help, Item
from .utils import client_address

CHARS = 20000
ABOUT = {"account": "your account", "order": "something you bought", "storage": "your cloud storage", "app": "an app you publish", "decision": "a decision you got"}
NEVER = "We never ask for your password or for a code. Do not write them here."


class QuestionForm(forms.Form):
    about = forms.ChoiceField(required=False, label="What is it about?")
    title = forms.CharField(max_length=200, min_length=4, label="In a few words")
    body = forms.CharField(max_length=CHARS, widget=forms.Textarea(attrs={"rows": 8}), label="Your question", help_text=NEVER)

    def __init__(self, *args, choices, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["about"].choices = [("", "Something else"), *choices]


class AddressForm(forms.Form):
    email = forms.EmailField(max_length=254, label="Your email address", help_text="We mail you a link. With it you write your question, and read our answer.")


class AnswerForm(forms.Form):
    body = forms.CharField(max_length=CHARS, widget=forms.Textarea(attrs={"rows": 5}), label="Your answer", help_text=NEVER)


def _asked(asked: str, choices) -> str:
    """What the link that led here was about, when it is on this list."""
    kind = asked.partition(":")[0]
    return asked if asked in dict(choices) else kind if kind in dict(choices) else ""


def _language(request) -> str:
    """The browser's, for the answer by mail and for whoever answers."""
    accepted = request.headers.get("Accept-Language", "").split(",")[0].split(";")[0].strip()
    return accepted[:16] if accepted.replace("-", "").isalnum() else get_language_from_request(request)


@never_cache
def page(request):
    if request.user.is_authenticated:
        return _signed_in(request)
    form = AddressForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        email = form.cleaned_data["email"].strip().lower()
        door = shield.enter("help", email, client_address(request), request.POST.get("shield_challenge", ""), request.POST.get("shield_nonce", ""))
        if not door.open:
            form.add_error(None, door.refused)
        else:
            link = conversations.address_link(email, request.GET.get("about", "")[:120])
            send_mail("ULTRA OS: write to us", render_to_string("mail/help_address.txt", {"link": link}), None, [email])
            return render(request, "help/check_mail.html", {"email": email})
    return render(request, "help/address.html", {"form": form, "signin": reverse("account:signin") + "?next=" + request.get_full_path()})


def _signed_in(request):
    asked = request.GET.get("about", "")
    choices = conversations.choices(request.user, asked=asked)
    form = QuestionForm(request.POST or None, choices=choices, initial={"about": _asked(asked, choices)})
    if request.method == "POST" and form.is_valid():
        if not request.user.email_verified:
            form.add_error(None, "Confirm your email address first: the link is in your mail.")
        elif services.items_by(request.user, 3600) >= settings.FEEDBACK_ITEMS_PER_HOUR:
            form.add_error(None, "That is a lot in one hour: come back a little later.")
        else:
            try:
                item = conversations.begin(title=" ".join(form.cleaned_data["title"].split()), body=form.cleaned_data["body"].strip(), author=request.user,
                                           about=form.cleaned_data["about"], channel=Help.PAGE, language=_language(request))
                return redirect("store:help_conversation", item.help.public_id)
            except conversations.Refused as refused:
                form.add_error("about", str(refused))
    mine = Item.objects.filter(kind=SUPPORT, author=request.user).select_related("help").order_by("-updated_at")[:20]
    return render(request, "help/write.html", {"form": form, "mine": _rows(mine, services.unread_of([item.pk for item in mine], request.user))})


def _rows(items, unread=None) -> list[dict]:
    return [{"item": item, "url": reverse("store:help_conversation", args=[item.help.public_id]) + (f"?secret={item.help.secret}" if item.author_id is None else ""),
             "unread": (unread or {}).get(item.pk, 0)} for item in items]


@never_cache
def write(request, token: str):
    """The mailed link: somebody who reads this address writes."""
    found = conversations.address_of(token)
    if found is None:
        return render(request, "help/over.html", status=404)
    email, about = found
    choices = conversations.choices(email=email)
    form = QuestionForm(request.POST or None, choices=choices, initial={"about": _asked(about, choices)})
    if request.method == "POST" and form.is_valid():
        if conversations.begun_today(email) >= conversations.PER_ADDRESS_A_DAY:
            form.add_error(None, "That is a lot for one day. Write on in one of the conversations below.")
        else:
            item = conversations.begin(title=" ".join(form.cleaned_data["title"].split()), body=form.cleaned_data["body"].strip(), email=email,
                                       about=form.cleaned_data["about"], channel=Help.PAGE, language=_language(request))
            return redirect(conversations.link(item.help))
    return _unseen(render(request, "help/write.html", {"form": form, "email": email, "mine": _rows(conversations.of_address(email))}))


def _unseen(response):
    """A page whose address is its key: told to no other site, and in no index."""
    response["Referrer-Policy"] = "no-referrer"
    response["X-Robots-Tag"] = "noindex"
    return response


@never_cache
def conversation(request, public_id: str):
    """One conversation: for the account it belongs to, or for whoever has
    its address with the secret."""
    secret = request.GET.get("secret", "")
    item = conversations.by_secret(public_id, secret) if secret else None
    if item is None and request.user.is_authenticated:
        item = Item.objects.filter(kind=SUPPORT, author=request.user, help__public_id=public_id).select_related("help").first()
    if item is None:
        if not request.user.is_authenticated and not secret:
            return redirect(reverse("account:signin") + "?next=" + request.get_full_path())
        raise Http404
    form = AnswerForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        if shield.tries("help-answer", public_id, client_address(request), settings.FEEDBACK_COMMENTS_PER_HOUR, shield.HOUR):
            form.add_error(None, "That is a lot in one hour: come back a little later.")
        else:
            try:
                conversations.answer(item, body=form.cleaned_data["body"].strip(), author=item.author)
                messages.success(request, "Sent. We mail you when there is an answer.")
                return redirect(request.get_full_path())
            except conversations.Refused as refused:
                form.add_error(None, str(refused))
    if item.author_id is not None:
        services.mark_seen(item, item.author)
    said = [{"entry": entry, "ours": entry.staff} for entry in item.entries.exclude(kind=Entry.NOTE)]
    about = conversations.describe(item)["about"]
    return _unseen(render(request, "help/conversation.html", {
        "item": item, "said": said, "about": about["title"] or ABOUT.get(about["kind"], ""), "form": form, "emptied": item.help.emptied_at is not None}))
