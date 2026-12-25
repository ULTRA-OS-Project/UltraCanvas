"""Settings, from the environment (or the EnvironmentFile systemd loads).

The administrator's token lives here and nowhere else: never in the database
(which holds only hashes of tokens and keys), never in a client."""

from __future__ import annotations

import os
from dataclasses import dataclass

DEFAULT_SYSTEM_PROMPT = (
    "You are a study assistant for students and teachers. Answer in the language of the question, "
    "explain step by step where it helps, and say so when you are not sure."
)


@dataclass
class Settings:
    database: str = "ultraai-pool.sqlite3"
    host: str = "127.0.0.1"
    port: int = 8795
    # The administrator: approves donors and institutions. Empty: the
    # management API answers 503.
    admin_token: str = ""
    # Whether somebody without an invitation may offer a computer or apply
    # for an institution. They wait until the administrator approves them;
    # off, an invitation is the only way in.
    open_applications: bool = True
    # What every conversation starts with, before the institution's own.
    system_prompt: str = DEFAULT_SYSTEM_PROMPT
    # Take e-mail addresses and telephone numbers out of what is sent to a
    # donor's computer. Names are not recognised: the chat page asks for
    # none to be written.
    redact: bool = True

    # ----- the limits of one question -----
    max_prompt_chars: int = 32000
    max_messages: int = 60
    max_output_tokens: int = 2048
    default_output_tokens: int = 1024
    # At the same time, per access key.
    active_per_key: int = 2
    # Questions waiting for a computer, in all; past it the pool says it is busy.
    max_waiting: int = 200

    # ----- times, in seconds -----
    poll_seconds: float = 25.0          # how long a computer's request for work is held
    session_timeout: float = 70.0       # a computer not heard from is gone
    job_silence: float = 45.0           # no word about a question: its computer is lost
    job_seconds: float = 600.0          # the longest one answer may take
    wait_seconds: float = 180.0         # the longest a question waits for a computer
    probe_seconds: float = 6 * 3600.0   # how often a computer is checked with a known question
    sweep_seconds: float = 5.0
    sample_seconds: float = 300.0       # how often the capacity is written down for the graph
    # Joining and applying, per address and hour.
    joins_per_hour: int = 10

    @classmethod
    def from_environment(cls) -> "Settings":
        s = cls()
        env = os.environ.get

        def on(name: str, default: bool) -> bool:
            value = env(name, "").strip().lower()
            return default if not value else value not in ("0", "false", "no", "off")

        s.database = env("ULTRAAI_POOL_DB", s.database)
        s.host = env("ULTRAAI_POOL_HOST", s.host)
        s.port = int(env("ULTRAAI_POOL_PORT", s.port))
        s.admin_token = env("ULTRAAI_POOL_ADMIN_TOKEN", "").strip()
        s.open_applications = on("ULTRAAI_POOL_OPEN_APPLICATIONS", s.open_applications)
        s.system_prompt = env("ULTRAAI_POOL_SYSTEM_PROMPT", s.system_prompt).strip()
        s.redact = on("ULTRAAI_POOL_REDACT", s.redact)
        s.max_output_tokens = int(env("ULTRAAI_POOL_MAX_OUTPUT_TOKENS", s.max_output_tokens))
        s.default_output_tokens = min(s.default_output_tokens, s.max_output_tokens)
        s.active_per_key = int(env("ULTRAAI_POOL_ACTIVE_PER_KEY", s.active_per_key))
        s.max_waiting = int(env("ULTRAAI_POOL_MAX_WAITING", s.max_waiting))
        s.wait_seconds = float(env("ULTRAAI_POOL_WAIT_SECONDS", s.wait_seconds))
        return s
