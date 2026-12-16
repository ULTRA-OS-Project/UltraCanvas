"""ULTRA OS News on the web: the public list and a post's page, and the
operator's pages where the staff write, publish and withdraw the posts
(news/). Writing is the role's `news.post` (accounts/roles.py); every
operator reads the list.

Version: 0.1.0
"""

from __future__ import annotations

from django.contrib import messages
from django.core.paginator import Paginator
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.http import require_POST

from ..news import services
from ..news.models import Post
from ..store.models import AuditEntry
from .forms import NewsPostForm
from .utils import may, operator_required, refuse_role


# ------------------------------------------------------------------ everybody

def news_list(request):
    category = request.GET.get("category", "")
    posts = Post.objects.live()
    if category in dict(Post.CATEGORIES):
        posts = posts.filter(category=category)
    else:
        category = ""
    page = Paginator(posts, 20).get_page(request.GET.get("page"))
    return render(request, "news/list.html", {"page": page, "categories": Post.CATEGORIES, "category": category})


def news_post(request, slug: str):
    post = get_object_or_404(Post, slug=slug)
    if not post.is_readable and not request.user.is_staff:
        raise Http404   # a draft or a scheduled post: only the staff see it ahead
    return render(request, "news/post.html", {"post": post})


# ------------------------------------------------------------------ the operator's

@operator_required
def operator_news(request):
    return render(request, "operator/news.html", {
        "posts": Post.objects.all().order_by("-created"),
        "history": AuditEntry.objects.filter(target_kind="news")[:15],
    })


@operator_required(to="news.post")
def operator_news_edit(request, pk: int | None = None):
    post = get_object_or_404(Post, pk=pk) if pk else Post()
    form = NewsPostForm(request.POST or None, instance=post)
    if request.method == "POST" and form.is_valid():
        post = services.save(form.save(commit=False), request.user)
        if "publish" in request.POST and not post.is_readable:
            services.publish(post, request.user)
            messages.success(request, f"“{post.title}” is published.")
        else:
            messages.success(request, f"“{post.title}” is saved ({post.state}).")
        return redirect("operator:news")
    return render(request, "operator/news_edit.html", {"form": form, "post": post if post.pk else None})


@require_POST
@operator_required
def operator_news_action(request, pk: int, action: str):
    if not may(request, "news.post"):
        return refuse_role(request)
    post = get_object_or_404(Post, pk=pk)
    if action == "publish":
        services.publish(post, request.user)
        messages.success(request, f"“{post.title}” is published.")
    elif action == "unpublish":
        services.unpublish(post, request.user)
        messages.success(request, f"“{post.title}” is a draft again.")
    elif action in ("pin", "unpin"):
        post.pinned = action == "pin"
        post.save(update_fields=["pinned", "updated"])
        services.audit(request.user, f"news.{action}", "news", post.slug)
        messages.success(request, f"“{post.title}”: {'pinned' if post.pinned else 'no longer pinned'}.")
    elif action == "delete":
        services.delete(post, request.user)
        messages.success(request, "The post is deleted.")
    else:
        raise Http404
    return redirect("operator:news")
