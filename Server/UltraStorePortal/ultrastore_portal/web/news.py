"""ULTRA OS News on the web: the public list and a post's page, and the
operator's pages where the staff write, publish and withdraw the posts
(news/). Writing is the role's `news.post` (accounts/roles.py); every
operator reads the list. A post's pictures are added, made its cover and
removed on its page (`operator_news_picture`).
"""

from __future__ import annotations

from django import forms
from django.contrib import messages
from django.core.exceptions import ValidationError
from django.core.paginator import Paginator
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.http import require_POST

from ..news import services
from ..accounts import operators
from ..news.models import Post, PostImage
from ..store.models import AuditEntry
from .forms import NewsPostForm, check_image
from .utils import may, operator_required, refuse_role


# ------------------------------------------------------------------ everybody

def news_list(request):
    category = request.GET.get("category", "")
    posts = Post.objects.live().select_related("cover")
    if category in dict(Post.CATEGORIES):
        posts = posts.filter(category=category)
    else:
        category = ""
    page = Paginator(posts, 20).get_page(request.GET.get("page"))
    return render(request, "news/list.html", {"page": page, "categories": Post.CATEGORIES, "category": category})


def news_post(request, slug: str):
    post = get_object_or_404(Post, slug=slug)
    if not post.is_readable and not (request.user.is_authenticated and operators.opens(request.user, "news") and not operators.factor_missing(request.user)):
        raise Http404   # a draft or a scheduled post: only who reads the news area sees it ahead
    return render(request, "news/post.html", {
        "post": post, "blocks": services.blocks(post),
        "cover_url": services.picture_card(post.cover)["url"] if post.cover else ""})


# ------------------------------------------------------------------ the operator's

@operator_required("news")
def operator_news(request):
    return render(request, "operator/news.html", {
        "posts": Post.objects.all().order_by("-created"),
        "history": AuditEntry.objects.filter(target_kind="news")[:15],
    })


@operator_required("news", to="news.post")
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
    return render(request, "operator/news_edit.html", {
        "form": form, "post": post if post.pk else None, "pictures": post.images.all() if post.pk else []})


@require_POST
@operator_required("news", to="news.post")
def operator_news_picture(request, pk: int, action: str):
    """A post's pictures: `add` (image, caption), `cover` and `remove`
    (picture), `uncover`."""
    post = get_object_or_404(Post, pk=pk)
    if action == "add":
        try:
            upload = forms.ImageField().clean(request.FILES.get("image"))
            check_image(upload)
        except ValidationError as refused:
            messages.error(request, " ".join(refused.messages))
        else:
            image = services.add_picture(post, upload, request.POST.get("caption", ""), request.user)
            if "cover" in request.POST:
                services.set_cover(post, image, request.user)
            messages.success(request, f"The picture is added. In the text: {image.markup}")
    elif action == "uncover":
        services.set_cover(post, None, request.user)
    elif action in ("cover", "remove"):
        image = get_object_or_404(PostImage, pk=request.POST.get("picture") or 0, post=post)
        if action == "cover":
            services.set_cover(post, image, request.user)
        else:
            services.remove_picture(image, request.user)
            messages.success(request, "The picture is removed.")
    else:
        raise Http404
    return redirect("operator:news_edit", post.pk)


@require_POST
@operator_required("news")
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
