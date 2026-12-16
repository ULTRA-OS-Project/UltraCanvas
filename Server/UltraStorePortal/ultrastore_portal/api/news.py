"""ULTRA OS News as a service (news/): the live posts as JSON - what the
desktop's *ULTRA OS News* widget reads - and as an Atom feed for any feed
reader. Open to everybody, no sign-in; answered "not modified" to a client
that sends back the ETag it was given.

GET /news/v1/posts?category=security&limit=20
GET /news/feed.atom

Version: 0.1.0
"""

from __future__ import annotations

from django.http import HttpResponse, HttpResponseNotModified
from django.views.decorators.http import require_GET

from ..news import services
from ..news.models import Post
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
