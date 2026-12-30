"""Cloud storage, as an application asks for it (storage/services.py for the
amounts, storage/files.py for the files):

    GET /v1/storage/plans    what every account has free, and what can be bought
    GET /v1/storage          what one account may keep and keeps: Authorization: Bearer <access token>
                             of the account's sign-in

The files, with the token of a sign-in that was granted the scope
`cloud_storage`. A path is "/Photos/2026/a.jpg"; "/" is the top:

    POST /v1/storage/list     {path, after?}  -> {folder, items: [{name, folder, size, modified}], next}
    POST /v1/storage/folder   {path}          -> {item, created}
    POST /v1/storage/upload   {path, size, modified?} -> {upload, method, url, headers, expires_in}
    POST /v1/storage/finish   {upload}        -> {item}
    POST /v1/storage/cancel   {upload}        -> {cancelled}
    POST /v1/storage/download {path}          -> {method, url, headers, expires_in, size, modified}
    POST /v1/storage/move     {from, to}      -> {item}
    POST /v1/storage/delete   {path}          -> {deleted}

A file for somebody without an account (storage/sharing.py; ChatCube's large
files). Whoever has the word gets the link, with no token at all:

    POST /v1/storage/share    {path}          -> {share}
    POST /v1/storage/unshare  {path}          -> {unshared}
    POST /v1/storage/shared   {share}         -> {method, url, headers, expires_in, size}

`upload` and `download` answer with a link to the storage itself: the
application makes that request with the method and exactly the headers
named, **without its account's token**, and then says `finish`. Everything
is a POST with a JSON body, so that the names of a person's files stand in
no web server's log of addresses.

Errors are {"error", "error_description"}; `storage_full` (507) carries
`used_bytes`, `limit_bytes`, `needed_bytes` and `url`, the page in the
browser for who wants more; `stopped` (423) says why the account stores
nothing new. A change of the limit is there the moment the
payment provider's report is in.

Version: 0.3.0 - share, unshare, shared; the largest file ChatCube sends (chatcube.file_bytes)
Version: 0.2.0 - the files
Version: 0.1.0
"""

from __future__ import annotations

import json
from functools import wraps

from django.urls import reverse
from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_GET, require_POST

from ..identity import hosts, provider
from ..storage import files, objects, services, sharing
from ..storage.models import StoredItem
from ..web.utils import too_many
from .views import answer, error

SCOPE = "cloud_storage"
UPLOADS_AN_HOUR = 5000   # of one account from one address
FETCHES_AN_HOUR = 2000   # shared files asked for from one address: a company, a school behind one


def _url() -> str:
    return hosts.store_root() + reverse("storage:home")


def _sold(gigabytes) -> dict:
    return {"gigabytes": gigabytes, "bytes": services.to_bytes(gigabytes)}


@require_GET
def plans(request):
    return answer({
        "free_bytes": services.to_bytes(services.free_gigabytes()), "currency": services.setting("currency"), "url": _url(), "connected": objects.connected(),
        # The largest file ChatCube sends through the storage: without paying, and with any of the plans.
        "chatcube": {"free_file_bytes": services.chat_file_bytes([]), "paid_file_bytes": services.paid_chat_file_bytes()},
        "plans": [{**_sold(plan.gigabytes), "name": plan.name, **{pricing: f"{plan.price(pricing):.2f}" for pricing in ("monthly", "yearly") if plan.price(pricing)}}
                  for plan in services.offers()]})


def _token(request) -> str:
    header = request.headers.get("Authorization", "")
    return header[7:].strip() if header.lower().startswith("bearer ") else ""


def _not_signed_in():
    response = error(401, "invalid_token", "The access token is missing, wrong, ran out, or was taken back")
    response["WWW-Authenticate"] = 'Bearer error="invalid_token"'
    return response


@never_cache
@require_GET
def mine(request):
    user = provider.person_of(_token(request))
    if user is None:
        return _not_signed_in()
    paid = [p for p in services.purchases(user) if p.lasts]
    return answer({
        "limit_bytes": services.to_bytes(services.limit_gigabytes(user, paid)), "free_bytes": services.to_bytes(services.base_gigabytes(user)), "url": _url(),
        "used_bytes": files.usage(user).used, "connected": objects.connected(), "chatcube": {"file_bytes": services.chat_file_bytes(paid)},
        "paid": [{**_sold(p.gigabytes), "cycle": p.order.cycle, "paid_until": p.order.paid_until.isoformat(), "renews": p.renews} for p in paid]})


# ------------------------------------------------------------------ the files

def _body(request) -> dict | None:
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        return None
    return body if isinstance(body, dict) else None


def _refusal(refused: files.Refused):
    detail = {**refused.detail, "url": _url()} if refused.code in ("storage_full", "not_in_plan") else refused.detail
    return answer({"error": refused.code, "error_description": refused.description, **detail}, refused.status)


def _of_files(view):
    """view(request, user, body) for an account's files: who asks and with
    which right, the body, and a refusal as the JSON error it names."""
    @csrf_exempt
    @never_cache
    @require_POST
    @wraps(view)
    def wrapper(request):
        token = _token(request)
        if provider.person_of(token) is None:
            return _not_signed_in()
        user = provider.person_with_scope(token, SCOPE)
        if user is None:
            response = error(403, "insufficient_scope", "This sign-in was not granted the cloud storage (scope cloud_storage)")
            response["WWW-Authenticate"] = 'Bearer error="insufficient_scope", scope="cloud_storage"'
            return response
        body = _body(request)
        if body is None:
            return error(400, "bad_request", "The body is a JSON object")
        try:
            return answer(view(request, user, body))
        except files.Refused as refused:
            return _refusal(refused)
    return wrapper


def _item(item: StoredItem) -> dict:
    return {"name": item.name, "folder": item.is_folder, "size": item.content.size if item.content else 0, "modified": item.modified.isoformat()}


def _link(link: objects.Link) -> dict:
    return {"method": link.method, "url": link.url, "headers": link.headers, "expires_in": link.seconds}


@_of_files
def listing(request, user, body):
    page = files.listing(user, body.get("path"), body.get("after"))
    return {"folder": page.of_folder, "items": [_item(item) for item in page.items], "next": page.next}


@_of_files
def folder(request, user, body):
    item, created = files.make_folder(user, body.get("path"))
    return {"item": _item(item), "created": created}


@_of_files
def upload(request, user, body):
    if too_many(request, "storage-upload", UPLOADS_AN_HOUR, 3600, key=str(user.pk)):
        raise files.Refused(429, "too_many_requests", "Too many uploads: try again in an hour")
    content, link = files.begin_upload(user, body.get("path"), body.get("size"), body.get("modified"))
    return {"upload": content.key, **_link(link)}


@_of_files
def finish(request, user, body):
    return {"item": _item(files.finish_upload(user, body.get("upload")))}


@_of_files
def cancel(request, user, body):
    files.cancel_upload(user, body.get("upload"))
    return {"cancelled": True}


@_of_files
def download(request, user, body):
    item, link = files.download(user, body.get("path"))
    return {**_link(link), "size": item.content.size, "modified": item.modified.isoformat()}


@_of_files
def move(request, user, body):
    return {"item": _item(files.move(user, body.get("from"), body.get("to")))}


@_of_files
def delete(request, user, body):
    return {"deleted": files.delete(user, body.get("path"))}


# ------------------------------------- a file for somebody without an account

@_of_files
def share(request, user, body):
    return {"share": sharing.share(user, body.get("path")).word}


@_of_files
def unshare(request, user, body):
    return {"unshared": sharing.unshare(user, body.get("path"))}


@csrf_exempt
@never_cache
@require_POST
def shared(request):
    """Asked without a token; one that is sent all the same is not looked at."""
    if too_many(request, "storage-shared", FETCHES_AN_HOUR, 3600):
        return error(429, "too_many_requests", "Too many files from this address: try again in an hour")
    body = _body(request)
    if body is None:
        return error(400, "bad_request", "The body is a JSON object")
    try:
        there, link = sharing.fetch(body.get("share"))
    except files.Refused as refused:
        return _refusal(refused)
    return answer({**_link(link), "size": there.item.content.size})
