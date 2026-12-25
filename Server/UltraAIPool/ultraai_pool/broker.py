"""Who is connected, what is waiting, and which computer answers what.

A donor's computer connects outward and asks for work (a request that is
held until there is some), so it opens no port of its own. It is told what
to answer and nothing about who asks. A question that its computer drops
before the first word goes to another one; after the first word the asker
is told that the answer broke off.

Everything here is in memory and on the event loop: a question and its
answer are gone when the asker has them."""

from __future__ import annotations

import asyncio
import random
import re
import secrets
import time
from dataclasses import dataclass, field
from typing import Any, AsyncIterator

from .config import Settings
from .store import Store, StoreError, number, text

AUTO = "auto"
OFFER_KINDS = ("model", "api")
# Wrong answers to a known question in a row before a donor is suspended.
FAILED_CHECKS_ALLOWED = 3
# A computer that has just failed a question gets no other for this long.
COOL_SECONDS = 60.0
RATE_LIMIT_SECONDS = 300.0
# Computers one donor connects at the same time.
COMPUTERS_PER_DONOR = 50
# How often a question is handed to another computer before the asker is told.
MAX_ATTEMPTS = 3

EMAIL_RE = re.compile(r"[\w.+-]+@[\w-]+(?:\.[\w-]+)+")
# International form only: a run of digits without the plus is as likely a sum.
PHONE_RE = re.compile(r"\+\d(?:(?:[ /.-]| ?\(|\) ?)?\d){7,14}")


def redacted(content: str) -> str:
    return PHONE_RE.sub("[telephone number]", EMAIL_RE.sub("[e-mail address]", content))


@dataclass
class Offer:
    id: str
    kind: str                       # "model": runs on the donor's computer; "api": the donor's AI API answers
    model: str
    runs_on: str = ""               # "gpu", "cpu", "" for an API
    context: int = 0
    tokens_per_second: float = 0.0  # measured here, never taken from the computer
    checked_at: float = 0.0         # when it last answered a known question right
    rest_until: float = 0.0


@dataclass
class Session:
    id: str
    donor: dict
    computer: str                   # the program's own name for this computer, to know it again
    offers: dict[str, Offer]
    slots: int
    hardware: dict
    seen: float
    active: dict[str, "Job"] = field(default_factory=dict)
    waiter: asyncio.Future | None = None
    closing: bool = False

    def free(self) -> int:
        return 0 if self.closing else max(0, self.slots - len(self.active))


@dataclass
class Job:
    id: str
    model: str
    messages: list[dict]
    max_tokens: int
    temperature: float | None
    owner: dict | None              # None: a known question, asked to check a computer
    created: float
    events: asyncio.Queue = field(default_factory=asyncio.Queue)
    expected: str = ""
    session: Session | None = None
    offer: Offer | None = None
    size: int = 0                   # its text, in characters
    attempts: int = 0
    not_by: set[str] = field(default_factory=set)
    started: float = 0.0
    first_word: float = 0.0
    heard: float = 0.0
    answer: str = ""
    next_part: int = 0
    over: bool = False              # answered, failed, or nobody waits for it any more


class Busy(StoreError):
    def __init__(self, description: str) -> None:
        super().__init__("busy", description, 503)


class Broker:
    def __init__(self, settings: Settings, store: Store) -> None:
        self.settings = settings
        self.store = store
        self.sessions: dict[str, Session] = {}
        self.waiting: list[Job] = []
        # The first figure for the graph once the computers have had a minute
        # to come back, or every restart would draw a fall to nothing.
        self._last_sample = time.monotonic() - settings.sample_seconds + min(60.0, settings.sample_seconds)
        # What a computer's offer showed in its last check, kept while the
        # computer rests: it is not checked again each time its owner gets up.
        self._known: dict[tuple, tuple[float, float]] = {}
        self._served: dict[str, float] = {}      # when an institution last had a question handed out

    # ----- the computers -----

    def connect(self, donor: dict, body: dict) -> Session:
        offers: dict[str, Offer] = {}
        listed = body.get("offers")
        if not isinstance(listed, list) or not listed or len(listed) > 50:
            raise StoreError("invalid_request", "offers is a list of 1 to 50 offers")
        for entry in listed:
            if not isinstance(entry, dict):
                raise StoreError("invalid_request", "an offer is an object")
            kind = entry.get("kind")
            if kind not in OFFER_KINDS:
                raise StoreError("invalid_request", f"an offer's kind is one of {', '.join(OFFER_KINDS)}")
            if kind == "api" and entry.get("terms_confirmed") is not True:
                raise StoreError("terms_not_confirmed",
                                 "an API is offered only by somebody who confirms that its terms allow answering other people")
            offer = Offer(id=text(entry.get("id"), "an offer's id", 200, needed=True), kind=kind,
                          model=text(entry.get("model"), "an offer's model", 200, needed=True),
                          runs_on=text(entry.get("runs_on"), "runs_on", 20) if kind == "model" else "",
                          context=number(entry.get("context"), "context", 10 ** 8))
            offers[offer.id] = offer
        said = body.get("hardware") if isinstance(body.get("hardware"), dict) else {}
        hardware = {"platform": text(said.get("platform"), "platform", 40), "gpu": text(said.get("gpu"), "gpu", 120),
                    "npu": text(said.get("npu"), "npu", 120),
                    "memory_bytes": number(said.get("memory_bytes"), "memory_bytes", 2 ** 46),
                    "gpu_memory_bytes": number(said.get("gpu_memory_bytes"), "gpu_memory_bytes", 2 ** 46)}
        computer = text(body.get("computer"), "computer", 64)
        own = [s for s in self.sessions.values() if s.donor["id"] == donor["id"]]
        for old in own:
            if computer and old.computer == computer:
                self.disconnect(old)     # the same computer, back before it was missed
        if len(own) >= COMPUTERS_PER_DONOR:
            raise StoreError("too_many_requests", f"one donor connects at most {COMPUTERS_PER_DONOR} computers", 429)
        session = Session(id=secrets.token_hex(12), donor=donor, computer=computer, offers=offers, hardware=hardware,
                          slots=min(max(number(body.get("slots"), "slots", 64), 1), 16), seen=time.monotonic())
        if computer:
            for offer in offers.values():
                offer.checked_at, offer.tokens_per_second = self._known.get(self._offer_key(session, offer), (0.0, 0.0))
        self.sessions[session.id] = session
        self.store.donor_seen(donor["id"])
        return session

    def session(self, donor: dict, session_id: Any) -> Session:
        session = self.sessions.get(session_id) if isinstance(session_id, str) else None
        if session is None or session.donor["id"] != donor["id"]:
            raise StoreError("unknown_session", "connect again", 409)
        session.donor = donor            # approved or suspended since
        session.seen = time.monotonic()
        return session

    async def poll(self, session: Session) -> dict | None:
        """The next question for this computer, or None after a while."""
        if session.waiter and not session.waiter.done():
            session.waiter.set_result(None)      # the computer asked again: the old request is over
        waiter = asyncio.get_running_loop().create_future()
        session.waiter = waiter
        self._hand_out()
        try:
            job = await asyncio.wait_for(asyncio.shield(waiter), self.settings.poll_seconds)
        except asyncio.TimeoutError:
            job = None
        except asyncio.CancelledError:
            # The computer went while a question was being handed to it.
            if waiter.done() and not waiter.cancelled() and waiter.result() is not None:
                self._lost(waiter.result(), "the computer went away")
            raise
        finally:
            if session.waiter is waiter:
                session.waiter = None
            session.seen = time.monotonic()
        if job is None and waiter.done() and not waiter.cancelled():
            job = waiter.result()
        if job is None:
            return None
        return {"id": job.id, "offer": job.offer.id, "model": job.offer.model, "messages": job.messages,
                "max_tokens": job.max_tokens, "temperature": job.temperature}

    def not_taken(self, session: Session, job_id: str) -> None:
        job = session.active.get(job_id)
        if job:
            self._lost(job, "the computer went away")

    def job_event(self, session: Session, job_id: str, body: dict) -> bool:
        """What a computer says about its question; False: stop, nobody waits."""
        job = session.active.get(job_id)
        if job is None or job.over:
            session.active.pop(job_id, None)
            self._hand_out()
            return False
        job.heard = time.monotonic()
        words = body.get("text")
        if words is not None and not isinstance(words, str):
            raise StoreError("invalid_request", "text is a text")
        if words:
            # A part sent twice (its answer got lost on the way) counts once.
            part = number(body.get("part"), "part")
            if part >= job.next_part:
                job.next_part = part + 1
                if not job.first_word:
                    job.first_word = job.heard
                job.answer += words
                if len(job.answer) > job.max_tokens * 32 + 4096:
                    self._failed(job, "the answer is longer than what was asked for")
                    return False
                job.events.put_nowait(("text", words))
        failure = body.get("error")
        if isinstance(failure, dict):
            if failure.get("code") == "rate_limited" and job.offer:
                job.offer.rest_until = time.monotonic() + RATE_LIMIT_SECONDS
            why = self._lost if failure.get("code") in ("too_long", "refused") else self._failed
            why(job, text(str(failure.get("message") or "the computer could not answer")[:300], "message", 300))
            return False
        done = body.get("done")
        if isinstance(done, dict):
            self._finished(job, done)
            return False
        return True

    def disconnect(self, session: Session) -> None:
        self.sessions.pop(session.id, None)
        session.closing = True
        if session.waiter and not session.waiter.done():
            session.waiter.set_result(None)
        for job in list(session.active.values()):
            self._lost(job, "the computer stopped sharing")

    def donor_changed(self, donor_id: str) -> None:
        """Approved or suspended: its computers hear of it now."""
        for session in [s for s in self.sessions.values() if s.donor["id"] == donor_id]:
            try:
                session.donor = self.store.donor(donor_id)
            except StoreError:
                self.disconnect(session)
                continue
            if session.donor["status"] == "suspended":
                for job in list(session.active.values()):
                    self._lost(job, "the computer was suspended")
        self._hand_out()

    # ----- the questions -----

    def ask(self, owner: dict, model: str, messages: list[dict], max_tokens: int, temperature: float | None) -> Job:
        active = [j for j in self.waiting + [j for s in self.sessions.values() for j in s.active.values()]
                  if j.owner and j.owner["key_id"] == owner["key_id"] and not j.over]
        if len(active) >= self.settings.active_per_key:
            raise StoreError("too_many_requests", "wait for the answer to your last question", 429)
        if len(self.waiting) >= self.settings.max_waiting:
            raise Busy("too many questions are waiting; try again in a few minutes")
        job = Job(id="uap-" + secrets.token_hex(12), model=model, messages=messages, max_tokens=max_tokens,
                  temperature=temperature, owner=owner, created=time.monotonic(),
                  size=sum(len(m["content"]) for m in messages))
        if not any(self._could(s, o, job) for s in self.sessions.values() for o in s.offers.values()):
            raise Busy("no computer that can answer this is connected right now; try again later"
                       if model == AUTO else f"no connected computer offers {model} right now")
        self.waiting.append(job)
        self._hand_out()
        return job

    async def listen(self, job: Job) -> AsyncIterator[tuple[str, Any]]:
        """The job's events: ("waiting", place), ("text", words), then
        ("done", {...}) or ("failed", why)."""
        try:
            told = -1
            while True:
                try:
                    event = await asyncio.wait_for(job.events.get(), 2.0 if job.session is None else 15.0)
                except asyncio.TimeoutError:
                    place = self.waiting.index(job) + 1 if job in self.waiting else 0
                    yield ("waiting", place) if place != told else ("still", place)
                    told = place
                    continue
                yield event
                if event[0] in ("done", "failed"):
                    return
        finally:
            self.forget(job)

    def forget(self, job: Job) -> None:
        """Nobody waits for the job any more. Its computer hears so when it
        next speaks about it, and is free again then."""
        job.over = True
        if job in self.waiting:
            self.waiting.remove(job)

    def models(self, allow_api: bool = True) -> list[str]:
        found = {o.model for s in self.sessions.values() if self._trusted(s) for o in s.offers.values()
                 if o.checked_at and (allow_api or o.kind != "api")}
        return sorted(found)

    # ----- matching -----

    @staticmethod
    def _trusted(session: Session) -> bool:
        return session.donor["status"] == "approved" and not session.closing

    @staticmethod
    def _offer_key(session: Session, offer: Offer) -> tuple:
        return session.donor["id"], session.computer, offer.id, offer.kind, offer.model

    def _could(self, session: Session, offer: Offer, job: Job) -> bool:
        """Whether this offer may ever answer the job (it may be busy now)."""
        return (self._trusted(session) and bool(offer.checked_at) and session.id not in job.not_by
                and (job.model == AUTO or offer.model == job.model)
                # Three characters a token: fewer in English, more in Hindi or Arabic.
                and (not offer.context or job.size // 3 + min(job.max_tokens, 512) <= offer.context)
                and (offer.kind != "api" or bool(job.owner and job.owner["allow_api"])))

    def _hand_out(self) -> None:
        now = time.monotonic()
        # The checks first: an offer answers nobody before it has answered a
        # known question, and again every few hours.
        for session in list(self.sessions.values()):
            if not self._ready(session) or not self._trusted(session):
                continue
            due = [o for o in session.offers.values() if o.rest_until <= now and
                   (not o.checked_at or now - o.checked_at > self.settings.probe_seconds)]
            if due and not any(j.owner is None for j in session.active.values()):
                self._give(session, due[0], self._known_question())
        if not self.waiting:
            return
        # Then the questions, the institution with the fewest running first and
        # of those the one served longest ago, so that a large university does
        # not keep a small one waiting.
        running: dict[str, int] = {}
        for session in self.sessions.values():
            for job in session.active.values():
                if job.owner and not job.over:
                    running[job.owner["institution_id"]] = running.get(job.owner["institution_id"], 0) + 1
        progress = True
        while progress and self.waiting:
            progress = False
            for job in sorted(self.waiting, key=lambda j: (running.get(j.owner["institution_id"], 0),
                                                           self._served.get(j.owner["institution_id"], 0.0), j.created)):
                best = None
                for session in self.sessions.values():
                    if not self._ready(session):
                        continue
                    for offer in session.offers.values():
                        if offer.rest_until > now or not self._could(session, offer, job):
                            continue
                        rank = (-len(session.active), offer.tokens_per_second)
                        if best is None or rank > best[0]:
                            best = (rank, session, offer)
                if best:
                    self.waiting.remove(job)
                    self._give(best[1], best[2], job)
                    institution = job.owner["institution_id"]
                    self._served[institution] = time.monotonic()
                    running[institution] = running.get(institution, 0) + 1
                    progress = True
                    break

    @staticmethod
    def _ready(session: Session) -> bool:
        return session.waiter is not None and not session.waiter.done() and session.free() > 0

    @staticmethod
    def _known_question() -> Job:
        a, b = random.randint(12, 89), random.randint(12, 89)
        ask = random.choice(("What is {} plus {}? Answer with the number only.", "Add {} and {}. Reply with the number only.",
                             "{} + {} = ? Give only the number.")).format(a, b)
        return Job(id="uap-" + secrets.token_hex(12), model=AUTO, messages=[{"role": "user", "content": ask}],
                   max_tokens=512, temperature=0.0, owner=None, created=time.monotonic(), expected=str(a + b))

    def _give(self, session: Session, offer: Offer, job: Job) -> None:
        job.session, job.offer = session, offer
        job.attempts += 1
        job.started = job.heard = time.monotonic()
        job.first_word, job.answer, job.next_part = 0.0, "", 0
        session.active[job.id] = job
        session.waiter.set_result(job)
        job.events.put_nowait(("started", offer.model))

    # ----- how a job ends -----

    def _release(self, job: Job) -> None:
        if job.session:
            job.session.active.pop(job.id, None)

    def _finished(self, job: Job, done: dict) -> None:
        now = time.monotonic()
        # The computer's own figures, held to what can be true: a token is at
        # least one byte of the text.
        output = min(number(done.get("output_tokens"), "output_tokens") or max(1, len(job.answer) // 4),
                     len(job.answer.encode("utf-8")) + 8)
        prompt = sum(len(m["content"].encode("utf-8")) for m in job.messages)
        spent = min(number(done.get("input_tokens"), "input_tokens") or max(1, prompt // 4), prompt + 64 * len(job.messages))
        if not job.answer.strip():
            self._failed(job, "the computer's answer was empty")
            return
        self._release(job)
        job.over = True
        seconds = now - (job.first_word or now)
        if job.owner is None:
            self._checked(job, output)
        else:
            if output >= 16 and seconds > 0.2:
                self._measure(job.offer, output / seconds)
            self.store.count_answer(job.id, job.session.donor["id"], job.owner, job.offer.model, job.offer.kind,
                                    spent, output, int((now - job.started) * 1000))
            reason = "length" if done.get("finish_reason") == "length" else "stop"
            job.events.put_nowait(("done", {"finish_reason": reason, "input_tokens": spent, "output_tokens": output,
                                            "model": job.offer.model, "kind": job.offer.kind}))
        self._hand_out()

    def _checked(self, job: Job, output: int) -> None:
        passed = re.search(rf"(?<!\d){job.expected}(?!\d)", job.answer) is not None
        failures = self.store.donor_checked(job.session.donor["id"], passed)
        offer = job.offer
        if passed:
            offer.checked_at = time.monotonic()
            if not offer.tokens_per_second:
                # The first figure, from the whole time the short answer took
                # (loading aside): low, and replaced by the first long answer.
                self._measure(offer, output / max(0.2, time.monotonic() - (job.first_word or job.started)))
            self._known[self._offer_key(job.session, offer)] = (offer.checked_at, offer.tokens_per_second)
            return
        self._known.pop(self._offer_key(job.session, offer), None)
        offer.checked_at = 0.0
        offer.rest_until = time.monotonic() + COOL_SECONDS
        if failures >= FAILED_CHECKS_ALLOWED:
            self.store.set_donor_status(job.session.donor["id"], "suspended")
            self.donor_changed(job.session.donor["id"])

    @staticmethod
    def _measure(offer: Offer, speed: float) -> None:
        speed = min(speed, 5000.0)
        offer.tokens_per_second = speed if not offer.tokens_per_second else 0.7 * offer.tokens_per_second + 0.3 * speed

    def _failed(self, job: Job, why: str) -> None:
        """Its computer could not answer: another one, or the asker is told."""
        if job.offer:
            job.offer.rest_until = max(job.offer.rest_until, time.monotonic() + COOL_SECONDS)
        self._lost(job, why)

    def _lost(self, job: Job, why: str) -> None:
        self._release(job)
        if job.over:
            self._hand_out()
            return
        if job.owner is None:
            job.over = True
        else:
            if job.session:
                job.not_by.add(job.session.id)
            job.session = None
            if job.first_word:
                job.over = True
                job.events.put_nowait(("failed", "the answer broke off: " + why))
            elif job.attempts >= MAX_ATTEMPTS or not any(self._could(s, o, job) for s in self.sessions.values()
                                                         for o in s.offers.values()):
                job.over = True
                job.events.put_nowait(("failed", "no computer could answer: " + why))
            else:
                self.waiting.append(job)
        self._hand_out()

    # ----- housekeeping -----

    def sweep(self) -> None:
        now = time.monotonic()
        s = self.settings
        for session in list(self.sessions.values()):
            waiting = session.waiter is not None and not session.waiter.done()
            heard = max([session.seen] + [j.heard for j in session.active.values()])
            if not waiting and now - heard > s.session_timeout:
                self.disconnect(session)
                continue
            for job in list(session.active.values()):
                if now - job.heard > s.job_silence:
                    self._failed(job, "the computer went silent")
                elif now - job.started > s.job_seconds:
                    self._failed(job, "the answer took too long")
        for key in [k for k, (at, _) in self._known.items() if now - at > s.probe_seconds]:
            del self._known[key]
        for job in list(self.waiting):
            if now - job.created > s.wait_seconds:
                self.waiting.remove(job)
                job.over = True
                job.events.put_nowait(("failed", "every computer is busy; try again in a few minutes"))
        self._hand_out()
        if now - self._last_sample >= s.sample_seconds:
            self._last_sample = now
            c = self.capacity()
            self.store.add_sample(c["computers"], c["apis"], c["tokens_per_second"], c["waiting"])

    # ----- what is connected -----

    def capacity(self) -> dict:
        """The connected capacity: what has passed its check, of approved donors."""
        out = {"computers": 0, "apis": 0, "busy": 0, "slots": 0, "tokens_per_second": 0.0, "memory_bytes": 0,
               "gpus": 0, "npus": 0, "waiting": len(self.waiting), "models": []}
        models: dict[str, dict] = {}
        for session in self.sessions.values():
            offers = [o for o in session.offers.values() if o.checked_at]
            if not offers or not self._trusted(session):
                continue
            if any(o.kind == "model" for o in offers):
                out["computers"] += 1
                out["memory_bytes"] += session.hardware["memory_bytes"]
                out["gpus"] += 1 if session.hardware["gpu"] else 0
                out["npus"] += 1 if session.hardware["npu"] else 0
            out["apis"] += sum(1 for o in offers if o.kind == "api")
            out["slots"] += session.slots
            out["busy"] += len([j for j in session.active.values() if j.owner])
            out["tokens_per_second"] += max(o.tokens_per_second for o in offers)
            for offer in offers:
                m = models.setdefault(offer.model, {"model": offer.model, "offers": 0, "tokens_per_second": 0.0})
                m["offers"] += 1
                m["tokens_per_second"] = round(max(m["tokens_per_second"], offer.tokens_per_second), 1)
        out["tokens_per_second"] = round(out["tokens_per_second"], 1)
        out["models"] = sorted(models.values(), key=lambda m: (-m["offers"], m["model"]))
        return out

    def offers_on_map(self) -> list[dict]:
        """Where the connected offers are, those near each other as one."""
        places: dict[tuple, dict] = {}
        for session in self.sessions.values():
            donor = session.donor
            offers = [o for o in session.offers.values() if o.checked_at]
            if not offers or not self._trusted(session) or not donor["on_map"] or donor["latitude"] is None:
                continue
            at = places.setdefault((donor["latitude"], donor["longitude"]),
                                   {"latitude": donor["latitude"], "longitude": donor["longitude"],
                                    "country": donor["country"], "computers": 0, "apis": 0, "tokens_per_second": 0.0})
            at["computers"] += 1 if any(o.kind == "model" for o in offers) else 0
            at["apis"] += sum(1 for o in offers if o.kind == "api")
            at["tokens_per_second"] = round(at["tokens_per_second"] + max(o.tokens_per_second for o in offers), 1)
        return sorted(places.values(), key=lambda p: (p["latitude"], p["longitude"]))
