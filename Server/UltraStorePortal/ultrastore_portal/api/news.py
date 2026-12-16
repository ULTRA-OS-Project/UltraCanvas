"""ULTRA OS News as a service (news/): the live posts as JSON - what the
desktop's *ULTRA OS News* widget reads - and as an Atom feed for any feed
reader. Open to everybody, no sign-in; answered "not modified" to a client
that sends back the ETag it was given.

GET /news/v1/posts?category=security&limit=20
GET /news/feed.atom

and the team's side, /news/v1/admin/..., for the ULTRA OS News Admin
application (below).

Version: 0.3.0 - a post's pictures: its cover in the feeds, the team's picture calls
Version: 0.2.0 - the team's JSON service (/news/v1/admin/...) for ULTRA OS News Admin
Version: 0.1.0
"""

from __future__ import annotations

import datetime as _dt

from django import forms
from django.core.exceptions import ValidationError
from django.db.models import Q
from django.forms.models import model_to_dict
from django.http import HttpResponse, HttpResponseNotModified, JsonResponse
from django.utils import timezone
from django.utils.dateparse import parse_datetime
from django.views.decorators.http import require_GET

from ..accounts import operators
from ..web.forms import NewsPostForm, check_image
from .feedback import Refused, bearer, body_of, optional_flag, route

from ..news import services
from ..news.models import Post, PostImage
from .views import answer, error


def _cached(request, make):
    tag = services.version_tag()
    if request.headers.get("If-None-Match") == tag:
        response = HttpResponseNotModified()
    else:
        response = make()
    response["ETag"] = tag
    response["Cache-Control"] = "public, max-age=300"
    response["Access-Control-Allow-Origin"] = "*"
    return response


@require_GET
def posts(request):
    category = request.GET.get("category", "")
    if category and category not in dict(Post.CATEGORIES):
        return error(400, "no_such_category", "The categories are " + ", ".join(dict(Post.CATEGORIES)))
    try:
        limit = int(request.GET.get("limit", "20"))
    except ValueError:
        return error(400, "bad_limit", "limit is a number from 1 to 50")
    return _cached(request, lambda: answer(services.feed(category, limit)))


@require_GET
def categories(request):
    return answer([{"id": key, "name": name} for key, name in Post.CATEGORIES])


@require_GET
def atom(request):
    return _cached(request, lambda: HttpResponse(services.atom(), content_type="application/atom+xml; charset=utf-8"))


# ------------------------------------------------------------------ the team's
#
# The ULTRA OS News Admin application (Apps/UltraNewsAdmin) writes the posts
# through these, with an operator's session from POST <root>/v1/operators/signin
# (api/operators.py) as its bearer - the same session UltraFeedback Admin
# uses. Every operator reads; writing is the role's news.post. What is
# done is audited as on the operator's pages (news/services.py).
#
#   GET    /news/v1/admin/me                        the operator, and may_write
#   GET    /news/v1/admin/posts[?state=&category=&q=]  every post, drafts and scheduled ones too
#   POST   /news/v1/admin/posts                     {title, summary, body?, category?, slug?, link?, pinned?,
#                                                    published_at?, expires_at?, publish?} -> the post (201)
#   GET    /news/v1/admin/posts/{id}
#   PUT    /news/v1/admin/posts/{id}                any of the fields above; a field left out stays
#   DELETE /news/v1/admin/posts/{id}
#   POST   /news/v1/admin/posts/{id}/publish        {at?}: now, or at a time to come
#   POST   /news/v1/admin/posts/{id}/unpublish      a draft again
#   POST   /news/v1/admin/posts/{id}/pictures       multipart/form-data: image (PNG, JPEG or WebP), caption?
#                                                    -> the picture (201)
#   PUT    /news/v1/admin/pictures/{id}             {caption}
#   DELETE /news/v1/admin/pictures/{id}             a cover it was leaves the post without one
#
# Times are ISO 8601 ("2026-12-16T10:00:00Z"; one without a zone is UTC);
# null or "" clears published_at / expires_at. `cover` in a post's body is
# the id of one of its pictures, null for none. A post comes with its
# `pictures` ({id, caption, width, height, url, thumb, small, markup}) and
# its `image` (the cover, as one of those, or null).

STATES = ("draft", "scheduled", "live", "ended")
FIELDS = ("title", "slug", "category", "summary", "body", "link", "pinned", "published_at", "expires_at")


def _who(request, *, writing: bool = False):
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    if writing and not operators.allowed(user.role, "news.post"):
        raise Refused(403, "forbidden", f"The role {user.role} reads the news and changes nothing")
    return user


def admin_card(post: Post) -> dict:
    out = services.card(post)
    out.update({"state": post.state, "body": post.body, "own_link": post.link, "author": post.author_name,
                "created": services.iso(post.created), "cover": post.cover_id,
                "pictures": [services.picture_card(image) for image in post.images.all()]})
    return out


def _when(value, name: str):
    if value is None or value == "":
        return None
    if not isinstance(value, str):
        raise Refused(400, "bad_request", f"{name} is an ISO 8601 time")
    parsed = parse_datetime(value.strip())
    if parsed is None:
        raise Refused(400, "bad_request", f"{name} is an ISO 8601 time, such as 2026-12-16T10:00:00Z")
    if timezone.is_naive(parsed):
        parsed = parsed.replace(tzinfo=_dt.timezone.utc)
    return parsed


def _post_or_404(post_id: int) -> Post:
    post = Post.objects.filter(pk=post_id).first()
    if post is None:
        raise Refused(404, "no_such_post", "There is no post with this id")
    return post


def _write(request, post: Post, user, body: dict) -> Post:
    """The body's fields over the post's, checked as the operator's page
    checks them (NewsPostForm), and saved."""
    data = model_to_dict(post, fields=FIELDS) if post.pk else {"category": Post.ANNOUNCEMENT, "pinned": False}
    for name in FIELDS:
        if name not in body:
            continue
        value = body[name]
        if name in ("published_at", "expires_at"):
            value = _when(value, name)
        elif name == "pinned":
            value = optional_flag(body, "pinned") or False
        elif value is None:
            value = ""
        elif not isinstance(value, str):
            raise Refused(400, "bad_request", f"{name} is a text")
        data[name] = value
    form = NewsPostForm(data, instance=post)
    if not form.is_valid():
        field, errors = next(iter(form.errors.items()))
        raise Refused(400, "invalid", f"{field}: {errors[0]}" if field != "__all__" else errors[0])
    saved = services.save(form.save(commit=False), user)
    if "cover" in body:
        cover = body["cover"]
        if cover in (None, "", 0):
            services.set_cover(saved, None, user)
        else:
            if isinstance(cover, bool) or not isinstance(cover, int):
                raise Refused(400, "bad_request", "cover is the id of one of the post's pictures, or null")
            image = saved.images.filter(pk=cover).first()
            if image is None:
                raise Refused(400, "invalid", "cover: the post has no picture with this id")
            services.set_cover(saved, image, user)
    if optional_flag(body, "publish") and not saved.is_readable:
        services.publish(saved, user)
    return saved


def admin_me(request):
    user = _who(request)
    return {**operators.describe(user), "may_write": operators.allowed(user.role, "news.post")}


def admin_posts(request):
    _who(request)
    posts = Post.objects.all().order_by("-created").select_related("cover").prefetch_related("images")
    category, state, query = request.GET.get("category", ""), request.GET.get("state", ""), request.GET.get("q", "").strip()
    if category:
        posts = posts.filter(category=category)
    if query:
        posts = posts.filter(Q(title__icontains=query) | Q(summary__icontains=query) | Q(body__icontains=query))
    cards = [admin_card(p) for p in posts[:500]]
    if state:
        if state not in STATES:
            raise Refused(400, "bad_request", "state is one of " + ", ".join(STATES))
        cards = [c for c in cards if c["state"] == state]
    return {"posts": cards, "total": len(cards)}


def admin_add(request):
    user = _who(request, writing=True)
    response = JsonResponse(admin_card(_write(request, Post(), user, body_of(request))), status=201, json_dumps_params={"ensure_ascii": False})
    response["Cache-Control"] = "no-store"
    return response


def admin_get(request, post_id: int):
    _who(request)
    return admin_card(_post_or_404(post_id))


def admin_put(request, post_id: int):
    user = _who(request, writing=True)
    return admin_card(_write(request, _post_or_404(post_id), user, body_of(request)))


def admin_delete(request, post_id: int):
    user = _who(request, writing=True)
    services.delete(_post_or_404(post_id), user)
    return {"deleted": post_id}


def admin_publish(request, post_id: int):
    user = _who(request, writing=True)
    post = _post_or_404(post_id)
    at = _when(body_of(request).get("at"), "at")
    services.publish(post, user, at)
    return admin_card(post)


def admin_unpublish(request, post_id: int):
    user = _who(request, writing=True)
    post = _post_or_404(post_id)
    services.unpublish(post, user)
    return admin_card(post)


def _picture_or_404(picture_id: int) -> PostImage:
    image = PostImage.objects.select_related("post").filter(pk=picture_id).first()
    if image is None:
        raise Refused(404, "no_such_picture", "There is no picture with this id")
    return image


def admin_picture_add(request, post_id: int):
    user = _who(request, writing=True)
    post = _post_or_404(post_id)
    upload = request.FILES.get("image")
    if upload is None:
        raise Refused(400, "bad_request", "The picture is the form field image (multipart/form-data)")
    try:
        upload = forms.ImageField().clean(upload)   # decodes it: upload.image
        check_image(upload)
    except ValidationError as refused:
        raise Refused(400, "invalid", " ".join(refused.messages)) from None
    image = services.add_picture(post, upload, request.POST.get("caption", ""), user)
    response = JsonResponse(services.picture_card(image), status=201, json_dumps_params={"ensure_ascii": False})
    response["Cache-Control"] = "no-store"
    return response


def admin_picture_put(request, picture_id: int):
    _who(request, writing=True)
    image = _picture_or_404(picture_id)
    caption = body_of(request).get("caption", "")
    if not isinstance(caption, str):
        raise Refused(400, "bad_request", "caption is a text")
    image.caption = caption.strip()[:200]
    image.save(update_fields=["caption"])
    return services.picture_card(image)


def admin_picture_delete(request, picture_id: int):
    user = _who(request, writing=True)
    services.remove_picture(_picture_or_404(picture_id), user)
    return {"deleted": picture_id}
