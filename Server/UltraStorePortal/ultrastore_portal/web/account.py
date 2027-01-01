"""Signing up, proving the address, signing in.

With two hosts (identity/hosts.py) these pages are the account's own, at
its address; what they link to and send people on to in the store is named
by its whole address then.

Version: 0.25.0 - the account's doors (accounts/shield.py): making an account, the
                  confirmation link again and a new password are counted in the
                  database and cost a network that asks often a puzzle (shield_ask);
                  signing in is counted there too, and an account that has had
                  wrong passwords costs every further try the puzzle
Version: 0.24.0 - and how much of it is used; leaving says that the files go too
Version: 0.22.0 - the profile says how much cloud storage the account has
Version: 0.12.0 - the second factor: a sign-in with the password of an account
                  that has one goes on to its code (signin_code), also when a
                  closed account comes back; the account's page for setting
                  it up, turning it off and new recovery codes (two_factor_page)
Version: 0.11.0 - a sign-up a service's request started says so in the mailed
                  link: opened where the browser cannot go back by itself
                  (another browser, half an hour later), it says where to
                  sign in instead of leaving the person in the store
Version: 0.10.0 - several accounts signed in on one browser: signing in
                  as someone else adds an account, `choose` picks the one to go
                  on with; signing up while signed in, and with a way back
                  (`next`) that the mailed link follows in the browser that
                  signed up
Version: 0.9.0 - the recovery keys applications left with the account, on its
                 page, each with *Remove*
Version: 0.8.0 - closing the account, deleting it, taking a deletion back,
                 and reactivating a closed one from the sign-in page
                 (accounts/closure.py)
Version: 0.4.0 - the account at an address of its own; signing in again when
                 a service asks for it; the services a person let in
Version: 0.1.0
"""

from __future__ import annotations

from django.contrib import messages
import time
from urllib.parse import parse_qs, urlencode, urlsplit

from django.contrib.auth import get_user_model, views as auth_views
from django.contrib.auth.decorators import login_required
from django.core.exceptions import NON_FIELD_ERRORS
from django.core.mail import send_mail
from django.http import HttpResponseRedirect, JsonResponse
from django.shortcuts import redirect, render
from django.template.loader import render_to_string
from django.urls import reverse, reverse_lazy
from django.utils.formats import date_format
from django.utils.http import url_has_allowed_host_and_scheme
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_http_methods, require_POST

from django.conf import settings

from .. import qr
from ..accounts import closure, shield, two_factor
from ..identity import hosts, provider, recovery, sessions
from ..identity.models import Client
from ..verify import people
from .forms import ClosedAccountResetForm, CodeForm, EmailForm, LeaveForm, PasswordForm, ProfileForm, SignInForm, SignUpForm
from .utils import client_address

User = get_user_model()
BACKEND = "django.contrib.auth.backends.ModelBackend"
# The account this browser's session just made, where the person was going
# and when: {"user", "next", "at"}. The mailed link, opened here, goes on
# from it - for as long as an application waits for its person to register
# (UltraAccountClient.h, kCreateAccountTimeoutMs); later, nobody is listening
# where the way back ends.
SIGNED_UP, ONWARD_SECONDS = "signed_up", 30 * 60
# The account whose password was just given here and whose second factor is
# still owed: {"user", "next", "at"}. Nobody is signed in by it.
SECOND_FACTOR, SECOND_FACTOR_SECONDS = "second_factor", 10 * 60


def _safe(request, target: str) -> str:
    """`target` when it is a path on this host - where a person goes on
    after signing in, choosing or signing up - and nothing otherwise:
    "//host" and "https://elsewhere" would send them away with a sign-in."""
    if (target.startswith("/") and not target.startswith("//")
            and url_has_allowed_host_and_scheme(target, allowed_hosts={request.get_host()}, require_https=request.is_secure())):
        return target
    return ""


def _next(request) -> str:
    return _safe(request, request.POST.get("next") or request.GET.get("next") or "")


def _with_next(url: str, target: str, **more) -> str:
    query = {**({"next": target} if target else {}), **more}
    return url + ("?" + urlencode(query) if query else "")


def _service_of(target: str):
    """The service whose sign-in request `target` is - the way back of a
    sign-up that request started - or None."""
    parts = urlsplit(target or "")
    if parts.path != reverse("oidc:authorize"):
        return None
    return Client.objects.filter(client_id=parse_qs(parts.query).get("client_id", [""])[0], active=True).first()


def send_verification(user, service=None) -> None:
    link = hosts.account_url("verify", user.verification_token(via=service.client_id if service else ""))
    send_mail(f"{hosts.brand()}: confirm your email address",
              render_to_string("mail/verify_email.txt", {"user": user, "link": link, "brand": hosts.brand(), "service": service}), None, [user.email])


def send_existing_account(user) -> None:
    link = hosts.account_url("password_reset")
    send_mail(f"{hosts.brand()}: you already have an account", render_to_string("mail/existing_account.txt", {"user": user, "link": link, "brand": hosts.brand()}), None, [user.email])


def signup(request):
    """A new account. Someone who is signed in may make another one - it is
    added beside theirs once its address is confirmed. With `next` (an
    application or a service sent the person here to register: the sign-in
    request, prompt=create) the browser that signs up remembers where it
    was going, and the mailed link, opened in it, goes on from there."""
    target = _next(request)
    form = SignUpForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        email = form.cleaned_data["email"]
        door = _at_the_door(request, "signup", email)
        if not door.open:
            form.add_error(None, door.refused)
        else:
            existing = User.objects.filter(email=email).first()
            # The answer is the same whether the address has an account or
            # not: only its owner learns which, by mail.
            if existing is None:
                user = User.objects.create_user(email, form.cleaned_data["password"], name=form.cleaned_data["name"])
                # Somebody an affiliate's link brought here is that affiliate's customer from now on.
                from ..affiliates import services as affiliates
                from .affiliates import last_click
                affiliates.signed_up(user, last_click(request))
                send_verification(user, _service_of(target))
                # Only for an account this very request made: the password
                # typed here is its own.
                request.session[SIGNED_UP] = {"user": user.pk, "next": target, "at": time.time()}
            elif existing.email_verified:
                send_existing_account(existing)
            else:
                send_verification(existing)
            return render(request, "account/check_mail.html", {
                "email": email, "onward": bool(target), "service": _service_of(target),
                # Confirmed somewhere else - another browser, a phone: the
                # way on from this page is the password, here.
                "go_on_url": _with_next(reverse("account:signin"), target, reauth="1", login_hint=email) if target else ""})
    signed_in = request.user.is_authenticated
    lead = "One account for every ULTRA OS shop and service." if hosts.split() else "One account for the developer console. Publishing an app starts here."
    if signed_in:
        lead = f"You are signed in as {request.user.email}. This makes another account; both stay signed in on this browser."
    below = [("Already have an account?", "Sign in", _with_next(reverse("account:signin"), target, **({"reauth": "1"} if signed_in else {})))]
    if sessions.accounts(request):
        below.insert(0, ("Signed in here already?", "Choose an account", _with_next(reverse("account:choose"), target)))
    return render(request, "form_page.html", {"form": form, "title": "Create an account", "submit": "Create account", "lead": lead, "below": below,
                                              "shield": "signup"})


def _at_the_door(request, door: str, email: str):
    """A request to make an account, to have the link mailed again or to
    reset a password: counted, and with the puzzle's solution when its
    network has to bring one (accounts/shield.py)."""
    return shield.enter(door, email, client_address(request), request.POST.get("shield_challenge", ""), request.POST.get("shield_nonce", ""))


@never_cache
@require_POST
def shield_ask(request):
    """What the page's script asks before it sends one of those forms: the
    puzzle this request will need - `{bits: 0}` for none, which is the rule."""
    door = request.POST.get("door", "")
    email = request.POST.get("email", "").strip().lower()
    if door not in (*shield.DOORS, shield.SIGN_IN) or not 3 <= len(email) <= 254 or "@" not in email:
        return JsonResponse({"bits": 0})          # the form says what is wrong with it
    answer = shield.ask_sign_in(email, client_address(request)) if door == shield.SIGN_IN else shield.ask(door, email, client_address(request))
    return JsonResponse(answer.puzzle or {"bits": 0})


def verify(request, token: str):
    """The mailed link proves the address, once. It signs the person in
    only as it does so - the first time, and when nobody else is signed in
    here: a link that kept signing in would be a second password with two
    days of life, and one that replaced whoever is signed in would let its
    sender put a person into the sender's account without their noticing.

    The one exception to "nobody else": the browser this very account was
    made in a moment ago (its session says so, and only the sign-up form,
    which is the account's own, writes that). There the new account is
    added beside whoever is signed in, and the person goes on to where the
    sign-up was sent from - an application's sign-in request, usually.

    Where the browser cannot go on by itself - the link was opened in
    another browser than the one that registered, or after the application
    stopped waiting - a sign-up that a service's request started ends on a
    page that says so and names the service to sign in at (the link carries
    its name), instead of in the store's console, where the person would
    be signed in and the application would know nothing of it."""
    user = User.from_verification_token(token)
    if user is None or not user.is_active:
        return render(request, "account/verify_failed.html", status=400)
    first = not user.email_verified
    if first:
        user.email_verified = True
        user.save(update_fields=["email_verified"])
    made = request.session.get(SIGNED_UP) or {}
    here = made.get("user") == user.pk
    waited = here and time.time() - float(made.get("at") or 0) < ONWARD_SECONDS
    onward = _safe(request, str(made.get("next") or "")) if waited else ""
    service = Client.objects.filter(client_id=User.verification_via(token), active=True).first() if User.verification_via(token) else None
    if first and (here or not request.user.is_authenticated):
        sessions.sign_in(request, user, backend=BACKEND)
        request.session.pop(SIGNED_UP, None)
        if not onward and service is not None:
            return render(request, "account/confirmed.html", {"service": service, "late": here})
        messages.success(request, "Your email address is confirmed.")
        return redirect(onward or hosts.store_url("console:home"))
    if request.user.is_authenticated and request.user.pk == user.pk:
        return redirect(onward or hosts.store_url("console:home"))
    if first and service is not None:
        # Confirmed, and nobody was signed in by it (someone else is signed
        # in here): the account signs in at the service that sent its owner
        # to register.
        return render(request, "account/confirmed.html", {"service": service, "late": False, "sign_in_first": True, "email": user.email})
    messages.success(request, "Your email address is confirmed. Sign in to go on." if first else "This address is already confirmed. Sign in to go on.")
    return redirect("account:signin")


def resend(request):
    form = EmailForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        door = _at_the_door(request, "resend", form.cleaned_data["email"])
        if door.open:
            user = User.objects.filter(email=form.cleaned_data["email"], email_verified=False, is_active=True).first()
            if user:
                # Asked for again in the browser that registered: the new
                # link names the same service the first one did.
                made = request.session.get(SIGNED_UP) or {}
                send_verification(user, _service_of(str(made.get("next") or "")) if made.get("user") == user.pk else None)
            return render(request, "account/check_mail.html", {"email": form.cleaned_data["email"]})
        form.add_error(None, door.refused)
    return render(request, "form_page.html", {"form": form, "title": "Send the confirmation link again", "submit": "Send the link", "shield": "resend"})


class SignIn(auth_views.LoginView):
    template_name = "form_page.html"
    authentication_form = SignInForm
    redirect_authenticated_user = True
    extra_context = {"title": "Sign in", "submit": "Sign in", "shield": shield.SIGN_IN}
    judged = False      # this request's password was looked at

    def dispatch(self, request, *args, **kwargs):
        # A service asked for the password again (prompt=login, max_age), or
        # the person adds another account: the page is shown to someone who
        # is signed in, too.
        if request.GET.get("reauth"):
            self.redirect_authenticated_user = False
        return super().dispatch(request, *args, **kwargs)

    def get_context_data(self, **kwargs):
        # Where the person was going goes with them to the sign-up page and
        # to the chooser: a sign-in an application started ends at the
        # application whichever of them it passes.
        context = super().get_context_data(**kwargs)
        target = self.get_redirect_url()
        below = [("New here?", "Create an account", _with_next(reverse("account:signup"), target)),
                 ("Forgot the password?", "Reset it", reverse("account:password_reset")),
                 ("No confirmation mail?", "Send it again", reverse("account:resend"))]
        if sessions.accounts(self.request):
            below.insert(0, ("Signed in here already?", "Choose an account", _with_next(reverse("account:choose"), target)))
        context["below"] = below
        return context

    def get_initial(self):
        return {**super().get_initial(), "username": self.request.GET.get("login_hint", "")}

    def get_default_redirect_url(self):
        return reverse("account:profile") if hosts.split() else super().get_default_redirect_url()

    def form_valid(self, form):
        # An account with a second factor is not signed in by its password
        # alone: the code comes first (signin_code).
        if two_factor.is_on(form.get_user()):
            return _owe_second_factor(self.request, form.get_user(), self.get_success_url())
        # Someone else signing in where a person is signed in: an account
        # more on this browser. The first one stays signed in beside it,
        # and so does what followed that sign-in elsewhere; *Sign out* ends
        # them all.
        sessions.sign_in(self.request, form.get_user())
        return HttpResponseRedirect(self.get_success_url())

    def post(self, request, *args, **kwargs):
        # Counted before the password is looked at - for the network at this
        # account, and with the puzzle an account that has had wrong passwords
        # costs every further try (accounts/shield.py).
        door = shield.sign_in(request.POST.get("username", ""), client_address(request),
                              request.POST.get("shield_challenge", ""), request.POST.get("shield_nonce", ""))
        if not door.open:
            form = self.get_form()
            form.is_valid()
            form.add_error(None, door.refused)
            return self.form_invalid(form)
        self.judged = True
        # A closed account does not sign in; its owner, with the right
        # password, is offered it back.
        closed = closure.closed_account(request.POST.get("username", ""), request.POST.get("password", ""))
        if closed is not None:
            return render(request, "account/reactivate.html", {"token": closure.reactivation_token(closed), "erase_after": closed.erase_after})
        return super().post(request, *args, **kwargs)


    def form_invalid(self, form):
        # A wrong password counts against the account, wherever it came from.
        if self.judged and form.has_error(NON_FIELD_ERRORS, code="invalid_login"):
            shield.sign_in_failed(self.request.POST.get("username", ""), client_address(self.request))
        return super().form_invalid(form)


def _owe_second_factor(request, user, target: str):
    request.session[SECOND_FACTOR] = {"user": user.pk, "next": target, "at": time.time()}
    return redirect("account:signin_code")


@never_cache
@require_http_methods(["GET", "POST"])
def signin_code(request):
    """The second step of a sign-in: the code of the account whose password
    was just given in this browser."""
    owed = request.session.get(SECOND_FACTOR) or {}
    fresh = time.time() - float(owed.get("at") or 0) < SECOND_FACTOR_SECONDS
    user = User.objects.filter(pk=owed.get("user"), is_active=True).first() if fresh else None
    if user is None:
        request.session.pop(SECOND_FACTOR, None)
        return redirect("account:signin")
    form = CodeForm(request.POST or None)
    if request.method == "POST":
        if shield.tries("signin-code", str(user.pk), client_address(request), 10, shield.QUARTER):
            form.is_valid()
            form.add_error(None, shield.TOO_MANY_TRIES)
        elif form.is_valid():
            if two_factor.check(user, form.cleaned_data["code"]):
                del request.session[SECOND_FACTOR]
                sessions.sign_in(request, user, backend=BACKEND)
                # Where the sign-in page was sending the person: checked there.
                return HttpResponseRedirect(str(owed.get("next") or "") or reverse("account:profile"))
            form.add_error("code", "That is not the code your app shows now, nor a recovery code that is still unused.")
    return render(request, "form_page.html", {
        "form": form, "title": "Two-factor sign-in", "submit": "Sign in", "lead": f"The password of {user.email} was right. Now the code.",
        "below": [("Not you?", "Sign in as someone else", reverse("account:signin") + "?reauth=1")]})


@never_cache
@require_http_methods(["GET", "POST"])
def choose(request):
    """Which account to go on with: one of those signed in on this browser,
    another one (the sign-in page), or a new one (the sign-up page). Where
    the person was going (`next` - a service's sign-in request, usually)
    goes with them whichever they take."""
    target = _next(request)
    if request.method == "POST":
        wanted = request.POST.get("account", "")
        if (request.user.is_authenticated and str(request.user.pk) == wanted) or sessions.switch(request, wanted):
            sessions.chose(request)
            return redirect(target or reverse("account:profile"))
        messages.error(request, "That account is no longer signed in here. Sign in again.")
        return redirect(_with_next(reverse("account:signin"), target, reauth="1"))
    listed = sessions.accounts(request)
    if not listed:
        return redirect(_with_next(reverse("account:signin"), target))
    return render(request, "account/choose.html", {
        "accounts": listed, "next": target,
        "add_url": _with_next(reverse("account:signin"), target, reauth="1"),
        "create_url": _with_next(reverse("account:signup"), target)})


class PasswordReset(auth_views.PasswordResetView):
    template_name = "form_page.html"
    form_class = ClosedAccountResetForm
    email_template_name = "mail/password_reset.txt"
    subject_template_name = "mail/password_reset_subject.txt"
    success_url = reverse_lazy("account:password_reset_done")
    extra_context = {"title": "Reset the password", "submit": "Mail me the link",
                     "lead": "We mail a link to the address, good for two days.", "shield": "reset"}

    def form_valid(self, form):
        door = _at_the_door(self.request, "reset", form.cleaned_data["email"])
        if not door.open:
            form.add_error(None, door.refused)
            return self.form_invalid(form)
        self.extra_email_context = {"base_url": hosts.account_root(), "brand": hosts.brand()}   # the link under the account's root, whatever host was asked
        return super().form_valid(form)


class PasswordResetConfirm(auth_views.PasswordResetConfirmView):
    template_name = "form_page.html"
    success_url = reverse_lazy("account:signin")
    extra_context = {"title": "Choose a new password", "submit": "Set the password"}

    def form_valid(self, form):
        messages.success(self.request, "The password is changed. Sign in with the new one.")
        return super().form_valid(form)   # every grant and sign-in ends with it (accounts.User.save)


class PasswordChange(auth_views.PasswordChangeView):
    template_name = "form_page.html"
    success_url = reverse_lazy("account:profile")
    extra_context = {"title": "Change the password", "submit": "Change the password"}

    def form_valid(self, form):
        messages.success(self.request, "The password is changed.")
        # Everything the old password started ends (accounts.User.save) -
        # but for the sign-in it is being changed in.
        form.user.keep_sign_in = self.request.session.get(sessions.SID, "")
        return super().form_valid(form)


class SignOut(auth_views.LogoutView):
    def get_default_redirect_url(self):
        return reverse("account:signin") if hosts.split() else super().get_default_redirect_url()


@login_required
def profile(request):
    form = ProfileForm(request.POST or None, instance=request.user)
    if request.method == "POST" and form.is_valid():
        form.save()
        people.renamed(request.user)
        messages.success(request, "Saved.")
        return redirect("account:profile")
    from ..affiliates import services as affiliates
    from ..storage import files, objects
    from ..storage import services as storage
    from ..storage.models import size_text
    paid = storage.purchases(request.user)
    return render(request, "account/profile.html", {
        "storage_url": hosts.store_url("storage:home") if paid or objects.connected() else "", "storage_limit": size_text(storage.limit_gigabytes(request.user, paid)),
        "storage_used": files.usage(request.user).used,
        "form": form, "console_url": hosts.store_url("console:home"), "services": provider.services_of(request.user),
        "two_factor": two_factor.is_on(request.user),
        "recovery_keys": recovery.keys_of(request.user), "others": [entry["user"] for entry in sessions.accounts(request) if not entry["current"]],
        "referred_by": affiliates.binding_of(request.user) if affiliates.enabled() else None})


@never_cache
@login_required
def two_factor_page(request):
    """The account's second factor: set up (the password, then the app's
    first code), turned off and given new recovery codes (the password).
    The recovery codes are on the page that made them, once."""
    user = request.user
    record = two_factor.of(user)
    password, code, codes = PasswordForm(user=user, prefix="password"), CodeForm(prefix="code"), None
    if request.method == "POST":
        action = request.POST.get("action", "")
        if action == "enable":
            code = CodeForm(request.POST, prefix="code")
            if shield.tries("two-factor", str(user.pk), client_address(request), 10, shield.QUARTER):
                code.is_valid()
                code.add_error(None, "Too many attempts. Wait fifteen minutes and try again.")
            elif code.is_valid():
                codes = two_factor.turn_on(user, code.cleaned_data["code"])
                if codes is None:
                    code.add_error("code", "That is not the code the app shows now. Check the clock of the phone, and try the next code.")
        elif action in ("setup", "disable", "codes"):
            password = PasswordForm(request.POST, user=user, prefix="password")
            if shield.tries("two-factor", str(user.pk), client_address(request), 10, shield.QUARTER):
                password.is_valid()
                password.add_error(None, "Too many attempts. Wait fifteen minutes and try again.")
            elif password.is_valid():
                if action == "setup":
                    two_factor.begin(user)
                elif action == "disable":
                    two_factor.turn_off(user)
                    messages.success(request, "Two-factor sign-in is off. The password alone signs this account in again.")
                else:
                    codes = two_factor.new_recovery_codes(user)
                if codes is None:
                    return redirect("account:two_factor")
        record = two_factor.of(user)
    code.fields["code"].help_text = ""   # here the page itself says which code
    waiting = record is not None and record.enabled_at is None
    url = two_factor.otpauth_url(record, hosts.brand()) if waiting else ""
    return render(request, "account/two_factor.html", {
        "on": record is not None and record.enabled_at is not None, "waiting": waiting, "since": record.enabled_at if record else None,
        "left": len(record.recovery) if record else 0, "codes": codes, "password": password, "code": code,
        "secret": " ".join(record.secret[i:i + 4] for i in range(0, len(record.secret), 4)) if waiting else "", "otpauth_url": url,
        "picture": qr.svg(qr.encode(url), size=220, title="The secret for the authenticator app") if waiting else ""})


@login_required
@require_POST
def remove_recovery_key(request, key_id: str):
    """A recovery key an application left with the account, taken off it:
    no code releases it again."""
    if recovery.remove(request.user, key_id):
        messages.success(request, "The recovery key is removed. The application it was for can no longer be recovered with a code from this account.")
    return redirect("account:profile")


@login_required
def leave(request):
    """Close the account or ask for its deletion, with the password."""
    user = request.user
    refused = closure.refusal(user)
    form = LeaveForm(request.POST or None, user=user, closed_days=settings.ACCOUNT_CLOSED_DAYS, grace_days=settings.ACCOUNT_DELETION_GRACE_DAYS)
    if request.method == "POST" and not refused:
        if shield.tries("leave", str(user.pk), client_address(request), 5, shield.QUARTER):
            form.is_valid()
            form.add_error(None, "Too many attempts. Wait fifteen minutes and try again.")
        elif form.is_valid():
            if form.cleaned_data["what"] == LeaveForm.CLOSE:
                closure.close(user)
                messages.success(request, f"The account is closed. Sign in again before {date_format(user.erase_after, 'j F Y')} to bring it back; after that it is removed.")
                return redirect("account:signin")   # the sign-in ended with the account
            closure.request_deletion(user)
            messages.success(request, f"The account will be deleted on {date_format(user.erase_after, 'j F Y')}. Until then you can keep it, from this page.")
            return redirect("account:profile")
    from ..storage import files

    return render(request, "account/leave.html", {"form": form, "refused": refused, "state": user.state, "erase_after": user.erase_after,
                                                  "stored": files.usage(user).used})


@login_required
@require_POST
def keep(request):
    """A deletion that was asked for, taken back."""
    if request.user.state == request.user.DELETING:
        closure.cancel_deletion(request.user)
        messages.success(request, "The deletion is cancelled. The account stays.")
    return redirect("account:profile")


@require_POST
def reactivate(request):
    """A closed account, brought back by whoever just gave its password on
    the sign-in page (the token says so, for a quarter of an hour)."""
    user = closure.from_reactivation_token(request.POST.get("token", ""))
    if user is None:
        messages.error(request, "That took too long, or the account is no longer closed. Sign in again.")
        return redirect("account:signin")
    closure.reactivate(user)
    messages.success(request, "Welcome back. The account is as you left it; the services it was signed in to need signing in again.")
    if two_factor.is_on(user):
        return _owe_second_factor(request, user, reverse("account:profile"))
    sessions.sign_in(request, user, backend=BACKEND)
    return redirect("account:profile")


@login_required
@require_POST
def forget_service(request, client_id: str):
    """A service's access taken back: the consent and every token it holds."""
    client = Client.objects.filter(client_id=client_id).first()
    if client is not None:
        provider.forget(request.user, client)
        messages.success(request, f"{client.name} no longer has access to your account.")
    return redirect("account:profile")
