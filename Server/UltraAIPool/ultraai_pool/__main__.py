"""python -m ultraai_pool - run the pool with uvicorn.

One process: the computers that are connected and the questions that are
waiting are held in memory, so the pool is not started with several workers."""

from __future__ import annotations

import uvicorn

from .app import create_app
from .config import Settings


def main() -> None:
    settings = Settings.from_environment()
    uvicorn.run(create_app(settings), host=settings.host, port=settings.port, workers=1,
                proxy_headers=True, forwarded_allow_ips="127.0.0.1", access_log=False)     # who asks is not written down


if __name__ == "__main__":
    main()
