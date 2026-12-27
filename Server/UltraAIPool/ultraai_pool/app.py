"""The HTTP API of the Ultra AI Pool.

Pages: / (what is connected, and where), /chat (a student's page),
/manage (the administrator's and an institution's).

For everybody:
  GET    /v1/pool/status            the connected capacity, the last day, the map
  POST   /v1/pool/donors            offer a computer or an API: {name, contact?, country?, place?,
                                    latitude?, longitude?, on_map?, invite?} -> {donor, token}
  POST   /v1/pool/institutions      apply for a university or school (the administrator approves)
  GET    /healthz

For a donor's program (Authorization: Bearer <donor token>):
  GET | PUT | DELETE /v1/pool/donor
  POST   /v1/worker/connect         {computer, offers, slots, hardware} -> {session, status, ...}
  POST   /v1/worker/poll            {session} -> {job} or 204 after a while
  POST   /v1/worker/jobs/{id}       {session, part?, text?, done?, error?} -> {go_on}
  POST   /v1/worker/disconnect      {session}

For those who ask (Authorization: Bearer <access key>), as OpenAI's API:
  GET    /v1/models
  GET    /v1/model/info             the same list as LiteLLM gives it (UltraAI's Fetch models)
  POST   /v1/chat/completions       text only, streamed or not
  GET    /v1/pool/key               the key's institution and what is left today
  POST   /v1/pool/reports           {answer, note?}

For the administrator (the token of the environment) and, marked *, an
institution's manager for its own institution:
  GET    /v1/manage/whoami *
  GET    /v1/manage/donors          POST /v1/manage/donors/{id}/{approve|suspend}, DELETE /v1/manage/donors/{id}
  GET | POST /v1/manage/invites     DELETE /v1/manage/invites/{id}
  GET | POST /v1/manage/institutions
  GET | PATCH /v1/manage/institutions/{id} *     DELETE: the administrator
  POST   /v1/manage/institutions/{id}/{approve|suspend|manager-token}
  GET | POST /v1/manage/institutions/{id}/keys *     DELETE .../keys/{key id} *
  GET    /v1/manage/institutions/{id}/usage *
  GET    /v1/manage/reports         POST /v1/manage/reports/{id}/close

Errors are {"error", "error_description"} with a 4xx or 503 status; under
/v1/chat, /v1/models they have the shape OpenAI's clients read."""

from __future__ import annotations

import asyncio
import contextlib
import hmac
import json
import math
import time
from pathlib import Path

from fastapi import Depends, FastAPI, Header, HTTPException, Request
from fastapi.responses import FileResponse, JSONResponse, PlainTextResponse, Response, StreamingResponse
from fastapi.staticfiles import StaticFiles

from . import __version__
from .broker import AUTO, Broker, redacted
from .config import Settings
from .store import Store, StoreError, now_iso

WEB = Path(__file__).parent / "web"
MAX_BODY = 1024 * 1024

# The pages load nothing from anywhere else, and nobody frames them.
PAGE_HEADERS = {
    "Content-Security-Policy": "default-src 'self'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'",
    "Referrer-Policy": "no-referrer", "X-Content-Type-Options": "nosniff", "Cache-Control": "no-cache",
}


def _bearer(authorization: str) -> str:
    return authorization[7:].strip() if authorization.lower().startswith("bearer ") else ""


def _messages(body: dict, settings: Settings, institution_prompt: str) -> list[dict]:
    listed = body.get("messages")
    if not isinstance(listed, list) or not listed:
        raise StoreError("invalid_request", "messages is a list of at least one message")
    if len(listed) > settings.max_messages:
        raise StoreError("too_long", f"a conversation is at most {settings.max_messages} messages; start a new one")
    system = [p for p in (settings.system_prompt, institution_prompt) if p]
    out: list[dict] = []
    for message in listed:
        role = message.get("role") if isinstance(message, dict) else None
        if role == "developer":
            role = "system"
        if role not in ("system", "user", "assistant"):
            raise StoreError("invalid_request", "a message's role is system, user or assistant")
        content = message.get("content")
        if isinstance(content, list):
            if not all(isinstance(p, dict) and p.get("type") == "text" and isinstance(p.get("text"), str) for p in content):
                raise StoreError("invalid_request", "the pool answers text only")
            content = "\n".join(p["text"] for p in content)
        if not isinstance(content, str):
            raise StoreError("invalid_request", "a message's content is a text")
        if settings.redact and role != "system":
            content = redacted(content)
        if role == "system":
            system.append(content)
        else:
            out.append({"role": role, "content": content})
    if not out or out[-1]["role"] != "user" or not out[-1]["content"].strip():
        raise StoreError("invalid_request", "the last message is the user's question")
    if system:
        out.insert(0, {"role": "system", "content": "\n\n".join(system)})
    if sum(len(m["content"]) for m in out) > settings.max_prompt_chars:
        raise StoreError("too_long", f"a conversation is at most {settings.max_prompt_chars} characters; start a new one")
    return out


def create_app(settings: Settings | None = None) -> FastAPI:
    settings = settings or Settings.from_environment()
    store = Store(settings.database)
    broker = Broker(settings, store)

    async def housekeeping() -> None:
        while True:
            broker.sweep()
            await asyncio.sleep(settings.sweep_seconds)

    @contextlib.asynccontextmanager
    async def lifespan(_app: FastAPI):
        task = asyncio.create_task(housekeeping())
        try:
            yield
        finally:
            task.cancel()
            for session in list(broker.sessions.values()):
                broker.disconnect(session)

    app = FastAPI(title="Ultra AI Pool", version=__version__, lifespan=lifespan)
    app.state.store, app.state.broker, app.state.settings = store, broker, settings

    def openai_shape(path: str) -> bool:
        return path.startswith("/v1/chat/") or path in ("/v1/models", "/v1/model/info")

    def refused(request: Request, status: int, code: str, description: str) -> JSONResponse:
        if openai_shape(request.url.path):
            return JSONResponse(status_code=status, content={"error": {"message": description, "type": code, "code": code}})
        return JSONResponse(status_code=status, content={"error": code, "error_description": description})

    @app.exception_handler(StoreError)
    async def store_error(request: Request, exc: StoreError):
        return refused(request, exc.status, exc.code, exc.description)

    @app.exception_handler(HTTPException)
    async def http_error(request: Request, exc: HTTPException):
        return refused(request, exc.status_code, "error", str(exc.detail))

    async def body_json(request: Request) -> dict:
        data = b""
        async for chunk in request.stream():
            data += chunk
            if len(data) > MAX_BODY:
                raise StoreError("too_long", "the request is too large", 413)
        try:
            body = json.loads(data or b"{}")
        except ValueError:
            raise StoreError("invalid_request", "the body is not JSON")
        if not isinstance(body, dict):
            raise StoreError("invalid_request", "the body is a JSON object")
        return body

    # ----- who is asking -----
    def donor(authorization: str = Header(default="")) -> dict:
        found = store.donor_by_token(_bearer(authorization))
        if not found:
            raise StoreError("unauthorized", "the token is not a donor's of this pool", 401)
        return found

    def access_key(authorization: str = Header(default="")) -> dict:
        owner = store.key_owner(_bearer(authorization))
        if not owner:
            raise StoreError("unauthorized", "the access key is not one of this pool's", 401)
        if owner["status"] != "approved":
            raise StoreError("forbidden", "the institution's access is switched off at the moment", 403)
        return owner

    def manager(authorization: str = Header(default="")) -> dict:
        token = _bearer(authorization)
        if settings.admin_token and hmac.compare_digest(token.encode(), settings.admin_token.encode()):
            return {"role": "admin", "institution": None}
        institution = store.institution_by_token(token) if token else None
        if institution:
            return {"role": "manager", "institution": institution["id"]}
        if not settings.admin_token:
            raise StoreError("not_configured", "the pool has no administrator token (ULTRAAI_POOL_ADMIN_TOKEN)", 503)
        raise StoreError("unauthorized", "the token is not one of this pool's", 401)

    def admin(who: dict = Depends(manager)) -> dict:
        if who["role"] != "admin":
            raise StoreError("forbidden", "only the pool's administrator may do this", 403)
        return who

    def own_institution(institution_id: str, who: dict = Depends(manager)) -> dict:
        if who["role"] != "admin" and who["institution"] != institution_id:
            raise StoreError("forbidden", "this is another institution's", 403)
        return who

    joins: dict[str, list[float]] = {}

    def may_join(request: Request) -> None:
        now, address = time.monotonic(), request.client.host if request.client else ""
        for known in [a for a, times in joins.items() if now - times[-1] > 3600]:
            del joins[known]
        recent = [t for t in joins.get(address, []) if now - t < 3600]
        if len(recent) >= settings.joins_per_hour:
            raise StoreError("too_many_requests", "too many applications from here; try again in an hour", 429)
        joins[address] = recent + [now]

    # ----- the pages -----
    app.mount("/static", StaticFiles(directory=WEB), name="static")

    def page(name: str):
        def show():
            return FileResponse(WEB / name, media_type="text/html; charset=utf-8", headers=PAGE_HEADERS)
        return show

    for path, name in (("/", "status.html"), ("/chat", "chat.html"), ("/manage", "manage.html")):
        app.get(path, include_in_schema=False)(page(name))

    @app.get("/healthz", response_class=PlainTextResponse)
    def healthz():
        if not settings.admin_token:
            return PlainTextResponse("ULTRAAI_POOL_ADMIN_TOKEN is not set", status_code=503)
        return "ok"

    # ----- what is connected -----
    @app.get("/v1/pool/status")
    async def status():
        users = [{"name": i["name"], "kind": i["kind"], "country": i["country"], "latitude": i["latitude"],
                  "longitude": i["longitude"], "active_today": i["answers_today"] > 0} for i in store.institutions_on_map()]
        # The graph has a point a quarter of an hour, the most that was
        # connected in it.
        quarters: dict[int, dict] = {}
        for sample in store.samples():
            at = sample["at"] // 900 * 900
            q = quarters.setdefault(at, {"at": now_iso(at), "computers": 0, "apis": 0, "tokens_per_second": 0.0})
            for figure in ("computers", "apis", "tokens_per_second"):
                q[figure] = max(q[figure], sample[figure])
        return {"version": __version__, "at": now_iso(), "open_applications": settings.open_applications,
                "capacity": broker.capacity(), "institutions": store.count_institutions(), "given": store.totals(),
                "last_day": [quarters[at] for at in sorted(quarters)], "offers": broker.offers_on_map(), "users": users}

    # ----- giving -----
    @app.post("/v1/pool/donors", status_code=201)
    async def join(request: Request):
        may_join(request)
        body = await body_json(request)
        invited = store.use_invite(body.get("invite"))
        if body.get("invite") and not invited:
            raise StoreError("invalid_invite", "the invitation is not valid or was used up", 403)
        if not invited and not settings.open_applications:
            raise StoreError("invite_needed", "this pool takes donors by invitation only", 403)
        made, token = store.add_donor(body, approved=invited)
        return {"donor": made, "token": token}

    @app.get("/v1/pool/donor")
    async def my_donor(who: dict = Depends(donor)):
        return who

    @app.put("/v1/pool/donor")
    async def change_my_donor(request: Request, who: dict = Depends(donor)):
        changed = store.change_donor(who["id"], await body_json(request))
        broker.donor_changed(who["id"])
        return changed

    @app.delete("/v1/pool/donor")
    async def leave(who: dict = Depends(donor)):
        store.delete_donor(who["id"])
        broker.donor_changed(who["id"])
        return {"deleted": who["id"]}

    @app.post("/v1/worker/connect")
    async def connect(request: Request, who: dict = Depends(donor)):
        if who["status"] == "suspended":
            raise StoreError("suspended", "the pool's administrator has suspended this donor", 403)
        session = broker.connect(who, await body_json(request))
        return {"session": session.id, "status": who["status"], "poll_seconds": settings.poll_seconds,
                "heartbeat_seconds": max(1.0, settings.job_silence / 4), "server": __version__}

    @app.post("/v1/worker/poll")
    async def poll(request: Request, who: dict = Depends(donor)):
        body = await body_json(request)
        if who["status"] == "suspended":
            raise StoreError("suspended", "the pool's administrator has suspended this donor", 403)
        session = broker.session(who, body.get("session"))
        job = await broker.poll(session)
        if job and await request.is_disconnected():
            broker.not_taken(session, job["id"])      # it went while it waited: somebody else's question now
        return {"job": job} if job else Response(status_code=204)

    @app.post("/v1/worker/jobs/{job_id}")
    async def job_event(job_id: str, request: Request, who: dict = Depends(donor)):
        body = await body_json(request)
        return {"go_on": broker.job_event(broker.session(who, body.get("session")), job_id, body)}

    @app.post("/v1/worker/disconnect")
    async def disconnect(request: Request, who: dict = Depends(donor)):
        body = await body_json(request)
        broker.disconnect(broker.session(who, body.get("session")))
        return {"disconnected": True}

    # ----- receiving -----
    def allowance(owner: dict) -> dict:
        """What the key may still use today; None where nothing limits it."""
        used_key = store.received_today(owner["institution_id"], owner["key_id"])["tokens"]
        used = store.received_today(owner["institution_id"])["tokens"]
        left = []
        if owner["key_daily_tokens"]:
            left.append(owner["key_daily_tokens"] - used_key)
        if owner["daily_tokens"]:
            left.append(owner["daily_tokens"] - used)
        return {"used_today": used_key, "left_today": max(0, min(left)) if left else None}

    @app.get("/v1/pool/key")
    async def my_key(owner: dict = Depends(access_key)):
        return {"label": owner["label"], "institution": owner["institution"], **allowance(owner),
                "models": broker.models(bool(owner["allow_api"])), "waiting": len(broker.waiting)}

    @app.get("/v1/models")
    async def models(owner: dict = Depends(access_key)):
        return {"object": "list", "data": [{"id": m, "object": "model", "created": 0, "owned_by": "ultra-ai-pool"}
                                           for m in [AUTO] + broker.models(bool(owner["allow_api"]))]}

    @app.get("/v1/model/info")
    async def model_info(owner: dict = Depends(access_key)):
        return {"data": [{"model_name": m, "model_info": {"mode": "chat", "task": "chat"}}
                         for m in [AUTO] + broker.models(bool(owner["allow_api"]))]}

    @app.post("/v1/chat/completions")
    async def chat(request: Request, owner: dict = Depends(access_key)):
        body = await body_json(request)
        if body.get("tools") or body.get("functions"):
            raise StoreError("invalid_request", "the pool does not offer tools")
        if body.get("n") not in (None, 1):
            raise StoreError("invalid_request", "the pool gives one answer at a time")
        messages = _messages(body, settings, owner["system_prompt"])
        wanted = body.get("max_completion_tokens", body.get("max_tokens"))
        if wanted is None:
            wanted = settings.default_output_tokens
        if isinstance(wanted, bool) or not isinstance(wanted, int) or wanted < 1:
            raise StoreError("invalid_request", "max_tokens is a whole number of 1 or more")
        temperature = body.get("temperature")
        if temperature is not None and (isinstance(temperature, bool) or not isinstance(temperature, (int, float))
                                        or not math.isfinite(temperature) or not 0 <= temperature <= 2):
            raise StoreError("invalid_request", "temperature is a number from 0 to 2")
        model = body.get("model") or AUTO
        if not isinstance(model, str) or len(model) > 200:
            raise StoreError("invalid_request", "model is a text")
        left = allowance(owner)["left_today"]
        if left is not None and left <= 0:
            raise StoreError("allowance_used", "today's allowance is used up; it starts again at midnight UTC", 429)
        limit = min(wanted, settings.max_output_tokens, left or settings.max_output_tokens)
        job = broker.ask(owner, model, messages, limit, float(temperature) if temperature is not None else None)
        created = int(time.time())

        def usage(done: dict) -> dict:
            return {"prompt_tokens": done["input_tokens"], "completion_tokens": done["output_tokens"],
                    "total_tokens": done["input_tokens"] + done["output_tokens"]}

        if not body.get("stream"):
            answer: list[str] = []
            async for kind, value in broker.listen(job):
                if await request.is_disconnected():
                    break
                if kind == "started":
                    answer.clear()
                elif kind == "text":
                    answer.append(value)
                elif kind == "failed":
                    raise StoreError("no_answer", value, 503)
                elif kind == "done":
                    return {"id": job.id, "object": "chat.completion", "created": created, "model": value["model"],
                            "choices": [{"index": 0, "message": {"role": "assistant", "content": "".join(answer)},
                                         "finish_reason": value["finish_reason"]}], "usage": usage(value)}
            return Response(status_code=499)

        with_usage = isinstance(body.get("stream_options"), dict) and body["stream_options"].get("include_usage") is True

        async def events():
            named = model

            def chunk(delta: dict, finish: str | None = None) -> str:
                return "data: " + json.dumps({"id": job.id, "object": "chat.completion.chunk", "created": created, "model": named,
                                              "choices": [{"index": 0, "delta": delta, "finish_reason": finish}]},
                                             ensure_ascii=False) + "\n\n"
            # Comments (": ...") are what an OpenAI client passes over; the
            # chat page reads the place in the queue from them.
            async for kind, value in broker.listen(job):
                if kind == "waiting":
                    yield f": waiting {value}\n\n"
                elif kind == "still":
                    yield ": still\n\n"
                elif kind == "started":
                    named = value
                    yield ": started\n\n"
                    yield chunk({"role": "assistant", "content": ""})
                elif kind == "text":
                    yield chunk({"content": value})
                elif kind == "failed":
                    yield "data: " + json.dumps({"error": {"message": value, "type": "no_answer", "code": "no_answer"}}) + "\n\n"
                elif kind == "done":
                    named = value["model"]
                    yield chunk({}, value["finish_reason"])
                    if with_usage:
                        yield "data: " + json.dumps({"id": job.id, "object": "chat.completion.chunk", "created": created,
                                                     "model": named, "choices": [], "usage": usage(value)}) + "\n\n"
                    yield "data: [DONE]\n\n"

        return StreamingResponse(events(), media_type="text/event-stream",
                                 headers={"Cache-Control": "no-cache", "X-Accel-Buffering": "no"})

    @app.post("/v1/pool/reports", status_code=201)
    async def report(request: Request, owner: dict = Depends(access_key)):
        body = await body_json(request)
        return store.add_report(body.get("answer"), owner, body.get("note"))

    # ----- managing -----
    @app.post("/v1/pool/institutions", status_code=201)
    async def apply(request: Request):
        may_join(request)
        if not settings.open_applications:
            raise StoreError("invite_needed", "this pool takes no applications; write to its administrator", 403)
        made = store.add_institution(await body_json(request), approved=False)
        return {"id": made["id"], "status": made["status"]}

    @app.get("/v1/manage/whoami")
    async def whoami(who: dict = Depends(manager)):
        return {**who, "server": __version__}

    @app.get("/v1/manage/donors")
    async def donors(_who: dict = Depends(admin)):
        connected: dict[str, list[dict]] = {}
        for s in broker.sessions.values():
            connected.setdefault(s.donor["id"], []).append(
                {"hardware": s.hardware, "offers": [{"model": o.model, "kind": o.kind, "checked": bool(o.checked_at),
                                                     "tokens_per_second": round(o.tokens_per_second, 1)} for o in s.offers.values()]})
        return {"donors": [{**d, "connected": connected.get(d["id"], [])} for d in store.donors()]}

    @app.post("/v1/manage/donors/{donor_id}/{action}")
    async def donor_action(donor_id: str, action: str, _who: dict = Depends(admin)):
        if action not in ("approve", "suspend"):
            raise StoreError("not_found", "no such action", 404)
        changed = store.set_donor_status(donor_id, "approved" if action == "approve" else "suspended")
        broker.donor_changed(donor_id)
        return changed

    @app.delete("/v1/manage/donors/{donor_id}")
    async def delete_donor(donor_id: str, _who: dict = Depends(admin)):
        store.delete_donor(donor_id)
        broker.donor_changed(donor_id)
        return {"deleted": donor_id}

    @app.get("/v1/manage/invites")
    async def invites(_who: dict = Depends(admin)):
        return {"invites": store.invites()}

    @app.post("/v1/manage/invites", status_code=201)
    async def add_invite(request: Request, _who: dict = Depends(admin)):
        body = await body_json(request)
        return store.add_invite(body.get("note"), body.get("uses"))

    @app.delete("/v1/manage/invites/{invite_id}")
    async def delete_invite(invite_id: str, _who: dict = Depends(admin)):
        store.delete_invite(invite_id)
        return {"deleted": invite_id}

    @app.get("/v1/manage/institutions")
    async def institutions(_who: dict = Depends(admin)):
        return {"institutions": store.institutions()}

    @app.post("/v1/manage/institutions", status_code=201)
    async def add_institution(request: Request, _who: dict = Depends(admin)):
        made = store.add_institution(await body_json(request), approved=True)
        return {"institution": made, "manager_token": store.new_manager_token(made["id"])}

    @app.get("/v1/manage/institutions/{institution_id}")
    async def institution(institution_id: str, _who: dict = Depends(own_institution)):
        return store.institution(institution_id)

    @app.patch("/v1/manage/institutions/{institution_id}")
    async def change_institution(institution_id: str, request: Request, who: dict = Depends(own_institution)):
        return store.change_institution(institution_id, await body_json(request), who["role"] == "admin")

    @app.delete("/v1/manage/institutions/{institution_id}")
    async def delete_institution(institution_id: str, _who: dict = Depends(admin)):
        store.delete_institution(institution_id)
        return {"deleted": institution_id}

    @app.get("/v1/manage/institutions/{institution_id}/usage")
    async def usage_by_day(institution_id: str, _who: dict = Depends(own_institution)):
        return {"days": store.received_by_day(institution_id)}

    @app.get("/v1/manage/institutions/{institution_id}/keys")
    async def keys(institution_id: str, _who: dict = Depends(own_institution)):
        return {"keys": store.keys(institution_id)}

    @app.post("/v1/manage/institutions/{institution_id}/keys", status_code=201)
    async def add_keys(institution_id: str, request: Request, _who: dict = Depends(own_institution)):
        body = await body_json(request)
        return {"keys": store.add_keys(institution_id, body.get("label"), body.get("count"), body.get("daily_tokens"))}

    @app.delete("/v1/manage/institutions/{institution_id}/keys/{key_id}")
    async def delete_key(institution_id: str, key_id: str, _who: dict = Depends(own_institution)):
        store.delete_key(institution_id, key_id)
        return {"deleted": key_id}

    @app.post("/v1/manage/institutions/{institution_id}/{action}")
    async def institution_action(institution_id: str, action: str, _who: dict = Depends(admin)):
        if action == "manager-token":
            return {"manager_token": store.new_manager_token(institution_id)}
        if action not in ("approve", "suspend"):
            raise StoreError("not_found", "no such action", 404)
        changed = store.set_institution_status(institution_id, "approved" if action == "approve" else "suspended")
        if action == "approve" and not changed["has_manager"]:
            return {"institution": store.institution(institution_id), "manager_token": store.new_manager_token(institution_id)}
        return {"institution": changed}

    @app.get("/v1/manage/reports")
    async def reports(_who: dict = Depends(admin)):
        return {"reports": store.reports()}

    @app.post("/v1/manage/reports/{report_id}/close")
    async def close_report(report_id: str, _who: dict = Depends(admin)):
        store.close_report(report_id)
        return {"closed": report_id}

    return app
