"""An app's ratings and reviews on the web: the section on the app's page,
all of them on a page of their own, writing one, marking one helpful,
reporting one - and the two who look after them: the publisher answers in
the console (shops_console.py, reviews), the operator takes one off the page
here. The rules are reviews/services.py's.

Everything is a link or a form: the pages work without a script.

Version: 0.1.0
"""

from __future__ import annotations

from urllib.parse import urlencode

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.contrib.auth.views import redirect_to_login
from django.core.paginator import Paginator
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.urls import reverse
from django.views.decorators.http import require_POST

from ..reviews import services
from ..reviews.models import AppReview, Helpful
from ..store.models import AuditEntry, Report
from ..store.services import Refused
from .forms import ReportForm
from .storefront import public_app_or_404
from .utils import operator_required, publisher_required, too_many

PAGE_SIZE = 20
ON_THE_APPS_PAGE = 4
WORDS = [(1, "Bad"), (2, "Poor"), (3, "Fair"), (4, "Good"), (5, "Excellent")]
REPORT_KINDS = [("spam", "Spam or advertising"), ("fake", "Not a real review"), ("abuse", "Insults, hate or threats"),
                ("personal", "Names or shows private data"), ("off-topic", "Not about this app"), ("other", "Something else")]


class AppReviewForm(forms.Form):
    rating = forms.TypedChoiceField(choices=[(stars, word) for stars, word in WORDS], coerce=int, widget=forms.RadioSelect,
                                    error_messages={"required": "Choose how many stars you give.", "invalid_choice": "One to five stars."})
    title = forms.CharField(max_length=120, required=False, label="In one line", widget=forms.TextInput(attrs={"placeholder": "What matters most to you"}))
    text = forms.CharField(max_length=4000, required=False, label="Your review", widget=forms.Textarea(attrs={
        "rows": 6, "placeholder": "What do you use it for? What works well, what does not?"}))
    name = forms.CharField(max_length=60, required=False, label="Signed", help_text="Everybody sees this name beside your review. Your email address is never shown.")


class ReviewReportForm(ReportForm):
    kind = forms.ChoiceField(choices=REPORT_KINDS, label="What is wrong")

    field_order = ["kind", "text", "reporter"]


class RemoveForm(forms.Form):
    reason = forms.CharField(max_length=300)


def section(request, app) -> dict:
    """What the reviews of an app show wherever they are shown."""
    mine = services.of(app, request.user)
    return {
        "app": app, "mine": mine, "why_not": services.refusal(app, request.user) if request.user.is_authenticated else "",
        "rows_by_stars": services.distribution(app) if app.rating_count else [], "sorts": services.SORTS, "words": WORDS,
        "voted": set(Helpful.objects.filter(user=request.user, review__app=app).values_list("review_id", flat=True)) if request.user.is_authenticated else set(),
    }


def all_reviews(request, app_id: str):
    app = public_app_or_404(app_id)
    if app.kind != "app":
        raise Http404
    sort = request.GET.get("sort", "")
    if sort not in dict(services.SORTS):
        sort = "helpful"
    stars = int(request.GET["stars"]) if request.GET.get("stars", "") in ("1", "2", "3", "4", "5") else 0
    page = Paginator(services.listed(app, sort, stars), PAGE_SIZE).get_page(request.GET.get("page"))
    return render(request, "reviews/all.html", {
        **section(request, app), "page": page, "sort": sort, "stars": stars, "count": app.rating_count,
        "query": urlencode({key: value for key, value in (("sort", sort if sort != "helpful" else ""), ("stars", stars)) if value})})


@login_required
def write(request, app_id: str):
    app = public_app_or_404(app_id)
    mine = services.of(app, request.user)
    why_not = services.refusal(app, request.user)
    if mine and not mine.removed_at:
        first = {"rating": mine.rating, "title": mine.title, "text": mine.text, "name": mine.name}
    else:
        first = {"name": services.public_name(request.user)}
    if request.GET.get("rating", "") in ("1", "2", "3", "4", "5"):   # the star somebody clicked on the app's page
        first["rating"] = int(request.GET["rating"])
    back = app.get_absolute_url() + "#reviews"
    if request.method == "POST" and request.POST.get("action") == "delete" and mine:
        try:
            services.take_back(mine)
            messages.success(request, "Your review is deleted.")
        except Refused as refused:
            messages.error(request, str(refused))
        return redirect(back)
    form = AppReviewForm(request.POST or None, initial=first)
    if request.method == "POST" and not why_not and form.is_valid():
        if too_many(request, "review", 20, 3600):
            form.add_error(None, "Too many reviews from this address. Try again later.")
        else:
            try:
                _, new = services.write(app, request.user, **form.cleaned_data)
            except Refused as refused:
                form.add_error(None, str(refused))
            else:
                messages.success(request, "Thank you. Your review is on the page." if new else "Your review is changed.")
                return redirect(back)
    chosen = form["rating"].value()
    return render(request, "reviews/write.html", {"app": app, "form": form, "mine": mine if mine and not mine.removed_at else None, "why_not": why_not, "words": WORDS,
                                                  "chosen": int(chosen) if str(chosen or "").isdecimal() else 0, "back": back})


def _one(app_id: str, pk: int) -> AppReview:
    app = public_app_or_404(app_id)
    review = get_object_or_404(services.shown(app), pk=pk)
    review.app = app
    return review


@require_POST
def helpful(request, app_id: str, pk: int):
    review = _one(app_id, pk)
    whole_list = reverse("store:app_reviews", args=[app_id])
    back = (whole_list if request.POST.get("from") == "all" else review.app.get_absolute_url()) + f"#review-{review.pk}"
    if not request.user.is_authenticated:   # to the review, not here: what a sign-in comes back to is a page
        return redirect_to_login(back)
    try:
        services.vote(review, request.user)
    except Refused as refused:
        messages.error(request, str(refused))
    return redirect(back)


def report(request, app_id: str, pk: int):
    review = _one(app_id, pk)
    form = ReviewReportForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        if too_many(request, "report", 10, 3600):
            form.add_error(None, "Too many reports from this address. Try again later.")
        else:
            made = Report.objects.create(target_kind="review", target=review.target, **form.cleaned_data)
            outcome = settings.BASE_URL + reverse("store:report_outcome", args=[made.public_id]) + f"?secret={made.secret}"
            return render(request, "store/report_done.html", {"app": review.app, "outcome_url": outcome})
    return render(request, "form_page.html", {
        "form": form, "title": f"Report the review by {review.name}", "submit": "Send the report", "cancel_url": review.app.get_absolute_url() + "#reviews",
        "lead": "A bad rating is no reason to remove a review. The report goes to the store's operator; who sent it stays with them."})


@require_POST
@publisher_required
def answer(request, pk: int):
    """The publisher's reply (the console's Reviews page)."""
    review = get_object_or_404(AppReview, pk=pk, app__publisher=request.publisher, removed_at__isnull=True)
    services.answer(review, request.POST.get("reply", ""))
    messages.success(request, "Your reply is on the app's page." if review.reply else "Your reply is gone.")
    return redirect(reverse("console:reviews") + f"#review-{review.pk}")


@operator_required(to="reports.handle")
def operator_review(request, pk: int):
    review = get_object_or_404(AppReview.objects.select_related("app__publisher", "author"), pk=pk)
    form = RemoveForm(request.POST or None)
    if request.method == "POST":
        try:
            if request.POST.get("action") == "restore":
                services.restore(review, request.user)
                messages.success(request, "The review is on the page again; its writer was told.")
            else:
                services.remove(review, request.user, form.cleaned_data["reason"] if form.is_valid() else "")
                messages.success(request, "The review is off the page; its writer was told why.")
        except Refused as refused:
            messages.error(request, str(refused))
        return redirect("operator:review", pk=review.pk)
    return render(request, "operator/review.html", {
        "review": review, "app": review.app, "reports": Report.objects.filter(target_kind="review", target=review.target)[:20],
        "history": AuditEntry.objects.filter(target_kind="review", target=review.target)[:20]})
