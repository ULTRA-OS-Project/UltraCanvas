- **CI: the ChatCube relay answered every request with a 500, failing
  `DirectProviderTests` on Linux.** opentelemetry-api 1.46.0 (2026-12-04)
  changed `opentelemetry._logs.get_logger`, and FastAPI 0.165's built-in
  telemetry still calls it the old way, so a fresh install of the relay's
  unpinned requirements raised a `TypeError` in `fastapi/telemetry/_asgi.py`
  on every request, `/healthz` included. The relay's `requirements.txt` and
  `pyproject.toml` hold `opentelemetry-api<1.46` until a FastAPI release
  follows the new signature.
