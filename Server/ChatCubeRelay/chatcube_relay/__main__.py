"""python -m chatcube_relay - run the relay with uvicorn."""

from __future__ import annotations

import logging

import uvicorn

from .app import create_app
from .config import Settings


def main() -> None:
    # uvicorn sets up its own loggers only: without this the relay's lines
    # below a warning (an SMS' id, the housekeeping) are written nowhere.
    logging.basicConfig()
    logging.getLogger("chatcube_relay").setLevel(logging.INFO)
    settings = Settings.from_environment()
    uvicorn.run(create_app(settings), host=settings.host, port=settings.port,
                proxy_headers=True, forwarded_allow_ips="127.0.0.1")


if __name__ == "__main__":
    main()
